import http from "node:http";
import net from "node:net";
import { spawn, type ChildProcess } from "node:child_process";
import type { FastifyInstance, FastifyReply, FastifyRequest } from "fastify";

type StudioState = {
  child: ChildProcess | null;
  port: number;
  starting: Promise<number> | null;
};

const state: StudioState = { child: null, port: 0, starting: null };

function sleep(ms: number) {
  return new Promise((r) => setTimeout(r, ms));
}

async function freePort(): Promise<number> {
  return new Promise((resolve, reject) => {
    const s = net.createServer();
    s.once("error", reject);
    s.listen(0, "127.0.0.1", () => {
      const addr = s.address();
      if (!addr || typeof addr === "string") {
        s.close();
        reject(new Error("could not allocate port"));
        return;
      }
      const p = addr.port;
      s.close((err) => (err ? reject(err) : resolve(p)));
    });
  });
}

async function waitReachable(port: number, timeoutMs = 20000): Promise<void> {
  const start = Date.now();
  while (Date.now() - start < timeoutMs) {
    try {
      await new Promise<void>((resolve, reject) => {
        const c = net.connect({ host: "127.0.0.1", port }, () => {
          c.end();
          resolve();
        });
        c.on("error", reject);
      });
      return;
    } catch {
      await sleep(200);
    }
  }
  throw new Error(`Prisma Studio did not become ready on 127.0.0.1:${port}`);
}

export function studioStatus() {
  return {
    running: Boolean(state.child && state.port && !state.child.killed),
    port: state.port || null,
    url: "/studio/",
  };
}

export async function ensureStudio(projectRoot: string): Promise<number> {
  if (state.port && state.child && !state.child.killed) {
    try {
      await waitReachable(state.port, 1500);
      return state.port;
    } catch {
      // fall through and restart
    }
  }
  if (state.starting) return state.starting;

  state.starting = (async () => {
    if (state.child) {
      try {
        state.child.kill("SIGTERM");
      } catch {
        /* ignore */
      }
      state.child = null;
      state.port = 0;
    }
    const port = await freePort();
    const child = spawn(
      "pnpm",
      [
        "-C",
        "prisma",
        "exec",
        "prisma",
        "studio",
        "--hostname",
        "127.0.0.1",
        "--port",
        String(port),
        "--browser",
        "none",
      ],
      {
        cwd: projectRoot,
        env: { ...process.env },
        stdio: ["ignore", "pipe", "pipe"],
      },
    );
    child.stdout?.on("data", () => {});
    child.stderr?.on("data", () => {});
    child.on("exit", () => {
      if (state.port === port) {
        state.port = 0;
        state.child = null;
      }
    });
    state.child = child;
    await waitReachable(port);
    state.port = port;
    return port;
  })();

  try {
    return await state.starting;
  } finally {
    state.starting = null;
  }
}

export function stopStudio() {
  if (state.child) {
    try {
      state.child.kill("SIGTERM");
    } catch {
      /* ignore */
    }
  }
  state.child = null;
  state.port = 0;
}

function studioUpstreamPath(url: string): string {
  const stripped = url.replace(/^\/studio/, "") || "/";
  return stripped.startsWith("/") ? stripped : `/${stripped}`;
}

export async function registerStudioProxy(app: FastifyInstance, projectRoot: string) {
  app.get("/studio", async (_req, reply) => reply.redirect("/studio/"));

  const proxy = async (req: FastifyRequest, reply: FastifyReply) => {
    const port = await ensureStudio(projectRoot);
    const path = studioUpstreamPath(req.raw.url || "/");

    await reply.hijack();
    const headers: http.OutgoingHttpHeaders = { ...req.headers, host: `127.0.0.1:${port}` };
    delete headers["connection"];
    delete headers["content-length"];

    const proxyReq = http.request(
      {
        hostname: "127.0.0.1",
        port,
        path,
        method: req.method,
        headers,
      },
      (proxyRes) => {
        reply.raw.writeHead(proxyRes.statusCode || 502, proxyRes.headers);
        proxyRes.pipe(reply.raw);
      },
    );
    proxyReq.on("error", (err) => {
      if (!reply.raw.headersSent) {
        reply.raw.writeHead(502, { "content-type": "text/plain" });
      }
      reply.raw.end(`studio proxy error: ${err.message}`);
    });

    if (req.raw.readable && req.method !== "GET" && req.method !== "HEAD") {
      req.raw.pipe(proxyReq);
    } else {
      proxyReq.end();
    }
  };

  // Both `/studio/` and nested assets (`/studio/assets/...`).
  app.all("/studio/", proxy);
  app.all("/studio/*", proxy);

  app.server.on("upgrade", (req, socket, head) => {
    if (!req.url?.startsWith("/studio")) return;
    void (async () => {
      try {
        const port = await ensureStudio(projectRoot);
        const path = studioUpstreamPath(req.url || "/");
        const headers = { ...req.headers, host: `127.0.0.1:${port}` };
        const proxyReq = http.request({
          hostname: "127.0.0.1",
          port,
          path,
          method: "GET",
          headers,
        });
        proxyReq.on("upgrade", (proxyRes, proxySocket, proxyHead) => {
          const lines = [`HTTP/1.1 101 Switching Protocols`];
          for (const [k, v] of Object.entries(proxyRes.headers)) {
            if (v == null) continue;
            if (Array.isArray(v)) v.forEach((x) => lines.push(`${k}: ${x}`));
            else lines.push(`${k}: ${v}`);
          }
          lines.push("", "");
          socket.write(lines.join("\r\n"));
          if (proxyHead?.length) proxySocket.write(proxyHead);
          if (head?.length) socket.write(head);
          proxySocket.pipe(socket);
          socket.pipe(proxySocket);
        });
        proxyReq.on("error", () => {
          try {
            socket.destroy();
          } catch {
            /* ignore */
          }
        });
        proxyReq.end();
      } catch {
        try {
          socket.destroy();
        } catch {
          /* ignore */
        }
      }
    })();
  });

  const shutdown = () => {
    stopStudio();
  };
  process.once("exit", shutdown);
  process.once("SIGTERM", () => {
    shutdown();
    // Let tsx watch finish teardown promptly.
    setTimeout(() => process.exit(0), 50);
  });
  process.once("SIGINT", () => {
    shutdown();
    setTimeout(() => process.exit(0), 50);
  });
}

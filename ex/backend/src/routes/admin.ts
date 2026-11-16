import { createHash } from "node:crypto";
import { spawn } from "node:child_process";
import { existsSync } from "node:fs";
import { mkdtemp, readFile, rm, utimes, writeFile } from "node:fs/promises";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import type { FastifyInstance } from "fastify";
import type { PrismaClient } from "@prisma/client";
import { ensureStudio, studioStatus } from "../worldman/studio.js";

const here = dirname(fileURLToPath(import.meta.url));
const backendRoot = resolve(here, "../..");
const projectRoot = resolve(backendRoot, "..");

function run(
  cmd: string,
  args: string[],
  opts: { cwd?: string; env?: NodeJS.ProcessEnv } = {},
): Promise<{ code: number; stdout: string; stderr: string }> {
  return new Promise((resolvePromise) => {
    const child = spawn(cmd, args, {
      cwd: opts.cwd ?? projectRoot,
      env: { ...process.env, ...opts.env },
      shell: false,
    });
    let stdout = "";
    let stderr = "";
    child.stdout?.on("data", (d) => {
      stdout += String(d);
    });
    child.stderr?.on("data", (d) => {
      stderr += String(d);
    });
    child.on("close", (code) => {
      resolvePromise({ code: code ?? 1, stdout, stderr });
    });
  });
}

function parseDatabaseUrl(url: string) {
  try {
    const u = new URL(url);
    const schema = u.searchParams.get("schema") || "demo";
    return {
      user: decodeURIComponent(u.username || "demo"),
      password: decodeURIComponent(u.password || ""),
      host: u.hostname || "127.0.0.1",
      port: u.port || "5432",
      database: (u.pathname || "/demo").replace(/^\//, "") || "demo",
      schema,
      url,
    };
  } catch {
    return {
      user: "demo",
      password: "",
      host: "127.0.0.1",
      port: "5432",
      database: "demo",
      schema: "demo",
      url,
    };
  }
}

async function readJson(path: string): Promise<Record<string, unknown>> {
  try {
    return JSON.parse(await readFile(path, "utf8")) as Record<string, unknown>;
  } catch {
    return {};
  }
}

async function packageVersion(rel: string): Promise<string> {
  const pkg = await readJson(join(projectRoot, rel, "package.json"));
  return typeof pkg.version === "string" ? pkg.version : "0.0.0";
}

export async function registerAdminRoutes(app: FastifyInstance, prisma: PrismaClient) {
  app.get("/admin/info", async () => {
    const wm = await readJson(join(projectRoot, "worldman.json"));
    const rootPkg = await readJson(join(projectRoot, "package.json"));
    const db = parseDatabaseUrl(process.env.DATABASE_URL || "");
    let dbOk = false;
    try {
      await prisma.$queryRaw`SELECT 1`;
      dbOk = true;
    } catch {
      dbOk = false;
    }
    const studio = studioStatus();
    return {
      data: {
        name: wm.name ?? "Contact Demo",
        repo: wm.repo ?? "demo",
        portBase: wm.portBase ?? Number(process.env.PORT_BASE || 369),
        status: wm.status ?? "full",
        specVersion: wm.specVersion ?? "1.0.0",
        listen: {
          backend: Number(process.env.PORT || 2369),
          web: Number(process.env.VITE_PORT || 4369),
        },
        versions: {
          demo: (rootPkg.version as string) || "0.1.0",
          backend: await packageVersion("backend"),
          web: await packageVersion("web"),
          node: process.version,
        },
        database: {
          name: db.database,
          schema: db.schema,
          host: db.host,
          port: db.port,
          user: db.user,
          passwordSet: Boolean(db.password),
          ok: dbOk,
        },
        prismaStudio: {
          running: studio.running,
          url: studio.url,
        },
        pid: process.pid,
        cwd: projectRoot,
      },
    };
  });

  app.post("/admin/backend/restart", async () => {
    // Touch a watched source file so `tsx watch` reloads without exiting the
    // parent process (concurrently -k would otherwise tear down the whole stack).
    const target = join(backendRoot, "src/index.ts");
    const now = new Date();
    await utimes(target, now, now);
    return {
      data: {
        ok: true,
        message: "reload requested via tsx watch",
        method: "utimes",
      },
    };
  });

  app.post("/admin/studio/start", async (_req, reply) => {
    try {
      await ensureStudio(projectRoot);
      return { data: { ok: true, ...studioStatus() } };
    } catch (e) {
      return reply.code(500).send({
        error: {
          code: "STUDIO_START_FAILED",
          message: e instanceof Error ? e.message : String(e),
        },
      });
    }
  });

  app.post("/admin/db/migrate", async (_req, reply) => {
    const r = await run("pnpm", ["-C", "prisma", "migrate:deploy"]);
    if (r.code !== 0) {
      return reply.code(500).send({
        error: { code: "MIGRATE_FAILED", message: r.stderr || r.stdout || "migrate failed" },
      });
    }
    return { data: { ok: true, stdout: r.stdout } };
  });

  app.post("/admin/db/reset", async (req, reply) => {
    const body = (req.body || {}) as {
      confirm?: boolean;
      seed?: boolean;
      database?: string;
      schema?: string;
      password?: string;
    };
    if (!body.confirm) {
      return reply.code(400).send({
        error: { code: "CONFIRM_REQUIRED", message: "pass { confirm: true }" },
      });
    }
    const db = parseDatabaseUrl(process.env.DATABASE_URL || "");
    if (body.database && body.database !== db.database) {
      return reply.code(400).send({
        error: {
          code: "DB_NAME_MISMATCH",
          message: `expected database ${db.database}`,
          details: { database: db.database, schema: db.schema },
        },
      });
    }
    if (body.schema && body.schema !== db.schema) {
      return reply.code(400).send({
        error: {
          code: "SCHEMA_MISMATCH",
          message: `expected schema ${db.schema}`,
        },
      });
    }
    if (body.password != null && body.password !== db.password) {
      return reply.code(403).send({
        error: { code: "PASSWORD_MISMATCH", message: "database password does not match" },
      });
    }

    const args = ["-C", "prisma", "exec", "prisma", "migrate", "reset", "--force", "--skip-generate"];
    if (!body.seed) args.push("--skip-seed");
    const r = await run("pnpm", args);
    if (r.code !== 0) {
      return reply.code(500).send({
        error: { code: "RESET_FAILED", message: r.stderr || r.stdout || "reset failed" },
      });
    }
    if (body.seed) {
      await run("pnpm", ["-C", "prisma", "db:seed"]);
    }
    return {
      data: {
        ok: true,
        seeded: Boolean(body.seed),
        database: db.database,
        schema: db.schema,
        stdout: r.stdout,
      },
    };
  });

  app.get("/admin/db/backup", async (_req, reply) => {
    const db = parseDatabaseUrl(process.env.DATABASE_URL || "");
    const tmp = await mkdtemp(join(tmpdir(), "demo-pg-"));
    const out = join(tmp, `${db.database}-${db.schema}.sql`);
    const env = {
      ...process.env,
      PGPASSWORD: db.password,
    };
    const r = await run(
      "pg_dump",
      [
        "-h",
        db.host,
        "-p",
        db.port,
        "-U",
        db.user,
        "-d",
        db.database,
        "--schema",
        db.schema,
        "-f",
        out,
      ],
      { env },
    );
    if (r.code !== 0 || !existsSync(out)) {
      await rm(tmp, { recursive: true, force: true });
      return reply.code(500).send({
        error: {
          code: "BACKUP_FAILED",
          message: r.stderr || "pg_dump failed (is PostgreSQL client installed?)",
        },
      });
    }
    const buf = await readFile(out);
    await rm(tmp, { recursive: true, force: true });
    reply.header("content-type", "application/sql; charset=utf-8");
    reply.header(
      "content-disposition",
      `attachment; filename="${db.database}-${db.schema}.sql"`,
    );
    return reply.send(buf);
  });

  app.post("/admin/db/restore", async (req, reply) => {
    const body = (req.body || {}) as { sql?: string; contentBase64?: string; confirm?: boolean };
    if (!body.confirm) {
      return reply.code(400).send({
        error: { code: "CONFIRM_REQUIRED", message: "pass { confirm: true }" },
      });
    }
    const sql =
      body.sql ||
      (body.contentBase64 ? Buffer.from(body.contentBase64, "base64").toString("utf8") : "");
    if (!sql.trim()) {
      return reply.code(400).send({
        error: { code: "EMPTY_SQL", message: "sql or contentBase64 required" },
      });
    }
    const db = parseDatabaseUrl(process.env.DATABASE_URL || "");
    const tmp = await mkdtemp(join(tmpdir(), "demo-pg-restore-"));
    const file = join(tmp, "restore.sql");
    await writeFile(file, sql, "utf8");
    const env = { ...process.env, PGPASSWORD: db.password };
    const r = await run(
      "psql",
      ["-h", db.host, "-p", db.port, "-U", db.user, "-d", db.database, "-f", file],
      { env },
    );
    await rm(tmp, { recursive: true, force: true });
    if (r.code !== 0) {
      return reply.code(500).send({
        error: { code: "RESTORE_FAILED", message: r.stderr || r.stdout || "psql failed" },
      });
    }
    return {
      data: {
        ok: true,
        bytes: Buffer.byteLength(sql),
        sha1: createHash("sha1").update(sql).digest("hex"),
      },
    };
  });
}

import { createHash } from "node:crypto";
import { mkdir, writeFile } from "node:fs/promises";
import { dirname, join } from "node:path";
import type { FastifyInstance } from "fastify";

export async function registerUpload(app: FastifyInstance) {
  app.post("/upload", async (req, reply) => {
    const body = await req.body;
    if (!(body instanceof Buffer) && typeof body !== "object") {
      return reply.code(400).send({ error: { code: "BAD_REQUEST", message: "expected multipart/raw" } });
    }
    // Accept JSON { filename, contentBase64 } for demo simplicity
    const payload = body as { filename?: string; contentBase64?: string };
    if (!payload?.contentBase64 || !payload.filename) {
      return reply.code(400).send({ error: { code: "BAD_REQUEST", message: "filename + contentBase64 required" } });
    }
    const buf = Buffer.from(payload.contentBase64, "base64");
    const h = createHash("sha1").update(buf).digest("hex");
    const ext = payload.filename.includes(".") ? payload.filename.split(".").pop()! : "bin";
    const rel = `${h.slice(0, 2)}/${h.slice(2, 4)}/${h}.${ext}`;
    const root = process.env.UPLOAD_DIR || join(process.cwd(), "../i-local/data/upload");
    const dest = join(root, rel);
    await mkdir(dirname(dest), { recursive: true });
    await writeFile(dest, buf);
    return { data: { sha1: h, path: rel } };
  });
}

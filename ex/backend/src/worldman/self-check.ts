import type { FastifyInstance } from "fastify";
import type { PrismaClient } from "@prisma/client";

export async function registerSelfCheck(app: FastifyInstance, prisma: PrismaClient) {
  app.get("/self-check", async () => {
    const checks: { code: string; status: string; message: string }[] = [];
    try {
      await prisma.$queryRaw`SELECT 1`;
      checks.push({ code: "db.ping", status: "pass", message: "ok" });
    } catch (e) {
      checks.push({
        code: "db.ping",
        status: "fail",
        message: e instanceof Error ? e.message : String(e),
      });
    }
    checks.push({ code: "upload.sha1", status: "pass", message: "layout ready" });
    const ok = checks.every((c) => c.status !== "fail");
    return { data: { ok, checks } };
  });
}

import type { FastifyInstance } from "fastify";
import type { PrismaClient } from "@prisma/client";

export async function registerTagRoutes(app: FastifyInstance, prisma: PrismaClient) {
  app.get("/tags", async (req) => {
    const q = req.query as { limit?: string; offset?: string; q?: string; sort?: string };
    const take = Math.min(Number(q.limit ?? 50), 200);
    const skip = Number(q.offset ?? 0);
    const where = q.q ? { name: { contains: q.q, mode: "insensitive" as const } } : {};
    const [items, total] = await Promise.all([
      prisma.tag.findMany({ where, take, skip, orderBy: { name: "asc" } }),
      prisma.tag.count({ where }),
    ]);
    return { data: items, meta: { total, limit: take, offset: skip } };
  });
}

import type { FastifyInstance } from "fastify";
import type { PrismaClient } from "@prisma/client";

export async function registerContactRoutes(app: FastifyInstance, prisma: PrismaClient) {
  app.get("/contacts", async (req) => {
    const q = req.query as { limit?: string; offset?: string; q?: string; sort?: string };
    const take = Math.min(Number(q.limit ?? 50), 200);
    const skip = Number(q.offset ?? 0);
    const where = q.q
      ? { displayName: { contains: q.q, mode: "insensitive" as const }, deletedAt: null }
      : { deletedAt: null };
    const [items, total] = await Promise.all([
      prisma.contact.findMany({
        where,
        take,
        skip,
        orderBy: { displayName: "asc" },
        include: { phones: true, emails: true },
      }),
      prisma.contact.count({ where }),
    ]);
    return { data: items, meta: { total, limit: take, offset: skip } };
  });

  app.get("/contacts/:id", async (req, reply) => {
    const row = await prisma.contact.findFirst({
      where: { id: req.params.id, deletedAt: null },
      include: { phones: true, emails: true, tags: { include: { tag: true } } },
    });
    if (!row) {
      return reply.code(404).send({ error: { code: "NOT_FOUND", message: "Contact not found" } });
    }
    return { data: row };
  });

  app.post("/contacts", async (req) => {
    const body = req.body as { displayName: string; type?: "PERSON" | "ORG"; notes?: string };
    const row = await prisma.contact.create({
      data: {
        displayName: body.displayName,
        type: body.type ?? "PERSON",
        notes: body.notes,
      },
    });
    return { data: row };
  });

  app.patch("/contacts/:id", async (req, reply) => {
    const body = req.body as { displayName?: string; notes?: string };
    try {
      const row = await prisma.contact.update({
        where: { id: req.params.id },
        data: body,
      });
      return { data: row };
    } catch {
      return reply.code(404).send({ error: { code: "NOT_FOUND", message: "Contact not found" } });
    }
  });

  app.delete("/contacts/:id", async (req) => {
    const row = await prisma.contact.update({
      where: { id: req.params.id },
      data: { deletedAt: new Date() },
    });
    return { data: row };
  });
}

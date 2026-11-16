import type { FastifyInstance } from "fastify";

export async function registerHealth(app: FastifyInstance) {
  app.get("/live", async () => ({ status: "ok" }));
  app.get("/ready", async () => ({ status: "ok" }));
  app.get("/api/v1/live", async () => ({ status: "ok" }));
  app.get("/api/v1/ready", async () => ({ status: "ok" }));
}

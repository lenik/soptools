import Fastify from "fastify";
import cors from "@fastify/cors";
import { PrismaClient } from "@prisma/client";
import { registerHealth } from "./worldman/health.js";
import { registerSelfCheck } from "./worldman/self-check.js";
import { registerChangelog } from "./worldman/changelog.js";
import { registerContactRoutes } from "./routes/contacts.js";
import { registerTagRoutes } from "./routes/tags.js";
import { registerUpload } from "./routes/upload.js";
import { registerAdminRoutes } from "./routes/admin.js";
import { registerStudioProxy } from "./worldman/studio.js";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const port = Number(process.env.PORT || 2369);
const prisma = new PrismaClient();
const projectRoot = resolve(dirname(fileURLToPath(import.meta.url)), "../..");

const app = Fastify({ logger: true });
await app.register(cors, { origin: true });

app.decorate("prisma", prisma);

await registerHealth(app);
await app.register(async (api) => {
  await registerSelfCheck(api, prisma);
  await registerChangelog(api);
  await registerContactRoutes(api, prisma);
  await registerTagRoutes(api, prisma);
  await registerUpload(api);
  await registerAdminRoutes(api, prisma);
}, { prefix: "/api/v1" });
await registerStudioProxy(app, projectRoot);

try {
  await app.listen({ port, host: "0.0.0.0" });
} catch (err) {
  app.log.error(err);
  process.exit(1);
}

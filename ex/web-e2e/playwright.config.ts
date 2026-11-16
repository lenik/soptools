import { defineConfig } from "@playwright/test";

const webPort = Number(process.env.WEB_PORT || 4369);

export default defineConfig({
  testDir: "./tests",
  use: {
    baseURL: `http://127.0.0.1:${webPort}`,
  },
});

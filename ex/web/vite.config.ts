import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import tailwindcss from "@tailwindcss/vite";

const webPort = Number(process.env.VITE_PORT || 4369);
const apiPort = Number(process.env.VITE_API_PORT || 2369);
const api = `http://127.0.0.1:${apiPort}`;

export default defineConfig({
  plugins: [react(), tailwindcss()],
  server: {
    port: webPort,
    proxy: {
      "/api": { target: api, changeOrigin: true },
      "/studio": { target: api, changeOrigin: true, ws: true },
    },
  },
});

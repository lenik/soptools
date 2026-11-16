import type { FastifyInstance } from "fastify";
import { readFile } from "node:fs/promises";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));

function parseDebianChangelog(text: string): { version: string; entries: string[] }[] {
  const blocks: { version: string; entries: string[] }[] = [];
  let cur: { version: string; entries: string[] } | null = null;
  for (const line of text.split("\n")) {
    const m = line.match(/^[\w.+-]+ \(([^)]+)\)/);
    if (m) {
      cur = { version: m[1], entries: [] };
      blocks.push(cur);
      continue;
    }
    if (!cur) continue;
    if (/^\s+--\s/.test(line)) continue;
    if (line.trim().startsWith("*")) {
      cur.entries.push(line.trim().replace(/^\*\s*/, ""));
      continue;
    }
    // Debian wraps long bullets onto indented continuation lines.
    if (cur.entries.length && /^\s+\S/.test(line)) {
      cur.entries[cur.entries.length - 1] += " " + line.trim();
    }
  }
  return blocks;
}

export async function registerChangelog(app: FastifyInstance) {
  app.get("/version", async (req) => {
    const q = req.query as { lang?: string };
    const lang = q.lang === "zh_CN" ? "zh_CN" : "en";
    const path = join(here, "..", "..", "changelog", lang);
    let text = "";
    try {
      text = await readFile(path, "utf8");
    } catch {
      text = "demo (0.1.0) unstable; urgency=low\n\n  * Initial demo\n\n -- Demo <demo@example.com>  Thu, 01 Jan 2026 00:00:00 +0000\n";
    }
    const changelog = parseDebianChangelog(text);
    return { data: { version: changelog[0]?.version ?? "0.1.0", changelog } };
  });
}

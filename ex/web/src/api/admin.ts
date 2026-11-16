const API = "/api/v1";

async function json<T>(res: Response): Promise<T> {
  if (!res.ok) {
    const body = await res.json().catch(() => ({}));
    const msg = (body as { error?: { message?: string } })?.error?.message || res.statusText;
    throw new Error(msg);
  }
  return res.json() as Promise<T>;
}

export type AdminInfo = {
  name: string;
  repo: string;
  portBase: number;
  status: string;
  specVersion: string;
  listen: { backend: number; web: number };
  versions: { demo: string; backend: string; web: string; node: string };
  database: {
    name: string;
    schema: string;
    host: string;
    port: string;
    user: string;
    passwordSet: boolean;
    ok: boolean;
  };
  prismaStudio: { running: boolean; url: string };
  pid: number;
  cwd: string;
};

function sleep(ms: number) {
  return new Promise((r) => setTimeout(r, ms));
}

export async function fetchAdminInfo() {
  return json<{ data: AdminInfo }>(await fetch(`${API}/admin/info`));
}

export async function restartBackend() {
  await json<{ data: { ok: boolean; message: string } }>(
    await fetch(`${API}/admin/backend/restart`, { method: "POST" }),
  );
  // Wait for tsx watch reload to come back.
  let lastErr: unknown;
  for (let i = 0; i < 40; i++) {
    await sleep(250);
    try {
      await fetchAdminInfo();
      return;
    } catch (e) {
      lastErr = e;
    }
  }
  throw lastErr instanceof Error ? lastErr : new Error("backend did not come back");
}

export async function runMigrate() {
  return json<{ data: { ok: boolean; stdout: string } }>(
    await fetch(`${API}/admin/db/migrate`, { method: "POST" }),
  );
}

export async function resetDatabase(opts: {
  confirm: boolean;
  seed: boolean;
  database: string;
  schema: string;
  password: string;
}) {
  return json<{ data: { ok: boolean; seeded: boolean } }>(
    await fetch(`${API}/admin/db/reset`, {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify(opts),
    }),
  );
}

export async function downloadBackup() {
  const res = await fetch(`${API}/admin/db/backup`);
  if (!res.ok) throw new Error(`backup failed ${res.status}`);
  const blob = await res.blob();
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = "demo-backup.sql";
  a.click();
  URL.revokeObjectURL(url);
}

export async function restoreBackup(sql: string) {
  return json<{ data: { ok: boolean; bytes: number } }>(
    await fetch(`${API}/admin/db/restore`, {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify({ sql, confirm: true }),
    }),
  );
}

export async function startStudio() {
  return json<{ data: { ok: boolean; url: string; running: boolean } }>(
    await fetch(`${API}/admin/studio/start`, { method: "POST" }),
  );
}

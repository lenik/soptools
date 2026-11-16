import { useEffect, useState, type ReactNode } from "react";
import { Link } from "react-router-dom";
import {
  downloadBackup,
  fetchAdminInfo,
  resetDatabase,
  restartBackend,
  restoreBackup,
  runMigrate,
  startStudio,
  type AdminInfo,
} from "../api/admin";

function Panel({ title, hint, children }: { title: string; hint?: string; children: ReactNode }) {
  return (
    <section className="overflow-hidden rounded-lg border border-line bg-panel shadow-sm">
      <div className="border-b border-line bg-white/50 px-4 py-3">
        <h3 className="m-0 text-base font-semibold">{title}</h3>
        {hint ? <p className="m-0 mt-1 text-sm text-muted">{hint}</p> : null}
      </div>
      <div className="p-0">{children}</div>
    </section>
  );
}

function KvTable({ rows }: { rows: [string, ReactNode][] }) {
  return (
    <table className="w-full border-collapse text-sm">
      <tbody>
        {rows.map(([k, v]) => (
          <tr key={k} className="border-b border-line/80 last:border-0">
            <th className="w-44 bg-white/40 px-4 py-2.5 text-left font-medium text-muted align-top">
              {k}
            </th>
            <td className="px-4 py-2.5 align-top">{v}</td>
          </tr>
        ))}
      </tbody>
    </table>
  );
}

function ActionRow({
  label,
  description,
  control,
}: {
  label: string;
  description: string;
  control: ReactNode;
}) {
  return (
    <tr className="border-b border-line/80 last:border-0">
      <td className="px-4 py-3 align-top">
        <div className="font-medium">{label}</div>
        <div className="mt-0.5 text-sm text-muted">{description}</div>
      </td>
      <td className="w-56 px-4 py-3 align-middle text-right">{control}</td>
    </tr>
  );
}

const btn =
  "inline-flex items-center justify-center rounded-md bg-ink px-3 py-1.5 text-sm font-medium text-white disabled:opacity-50";
const btnDanger =
  "inline-flex items-center justify-center rounded-md bg-bad px-3 py-1.5 text-sm font-medium text-white disabled:opacity-50";
const field =
  "mt-1 w-full max-w-xs rounded border border-line bg-white px-2 py-1.5 text-sm";

export function AdminPage() {
  const [info, setInfo] = useState<AdminInfo | null>(null);
  const [msg, setMsg] = useState<string | null>(null);
  const [err, setErr] = useState<string | null>(null);
  const [dbName, setDbName] = useState("");
  const [schema, setSchema] = useState("");
  const [password, setPassword] = useState("");
  const [withSeed, setWithSeed] = useState(true);
  const [busy, setBusy] = useState(false);

  const refresh = () =>
    fetchAdminInfo()
      .then((r) => {
        setInfo(r.data);
        setDbName(r.data.database.name);
        setSchema(r.data.database.schema);
      })
      .catch((e) => setErr(String(e)));

  useEffect(() => {
    refresh();
  }, []);

  async function run(label: string, fn: () => Promise<unknown>) {
    setBusy(true);
    setErr(null);
    setMsg(null);
    try {
      await fn();
      setMsg(label);
      await refresh();
    } catch (e) {
      setErr(String(e));
    } finally {
      setBusy(false);
    }
  }

  return (
    <div className="space-y-5">
      <div className="rounded-lg border border-line bg-panel px-4 py-4 shadow-sm">
        <h2 className="m-0 text-lg font-semibold">Admin</h2>
        <p className="mt-1 mb-0 text-sm text-muted">
          Local module controls. Open the app via{" "}
          <Link to="/contacts" className="font-medium">
            Contacts
          </Link>
          .
        </p>
        {err && <p className="mb-0 mt-3 text-sm text-bad">{err}</p>}
        {msg && <p className="mb-0 mt-3 text-sm text-good">{msg}</p>}
      </div>

      {!info ? (
        <p className="text-sm text-muted">Loading…</p>
      ) : (
        <>
          <Panel title="Project" hint="Identity, ports, and package versions.">
            <KvTable
              rows={[
                ["Name", info.name],
                ["Repository", info.repo],
                ["Port base", info.portBase],
                ["Spec version", info.specVersion],
                ["Status", info.status],
                [
                  "Listening",
                  `API ${info.listen.backend} · Web ${info.listen.web}`,
                ],
                [
                  "Versions",
                  `demo ${info.versions.demo} · backend ${info.versions.backend} · web ${info.versions.web} · node ${info.versions.node}`,
                ],
                ["Process ID", info.pid],
                ["Working directory", <code className="text-xs">{info.cwd}</code>],
              ]}
            />
          </Panel>

          <Panel
            title="Server"
            hint="Reload the API process. Safe under `tsx watch` — does not stop the web UI."
          >
            <table className="w-full border-collapse text-sm">
              <tbody>
                <ActionRow
                  label="Restart the server"
                  description="Applies a soft reload so new code and env are picked up."
                  control={
                    <button
                      type="button"
                      className={btn}
                      disabled={busy}
                      onClick={() =>
                        run("Server restarted", async () => {
                          await restartBackend();
                        })
                      }
                    >
                      Restart
                    </button>
                  }
                />
              </tbody>
            </table>
          </Panel>

          <Panel
            title="Database"
            hint="Confirm name / schema / password before destructive actions."
          >
            <KvTable
              rows={[
                ["Host", `${info.database.host}:${info.database.port}`],
                [
                  "Reachable",
                  info.database.ok ? (
                    <span className="text-good">yes</span>
                  ) : (
                    <span className="text-bad">no</span>
                  ),
                ],
                [
                  "Database name",
                  <input
                    className={field}
                    value={dbName}
                    onChange={(e) => setDbName(e.target.value)}
                    autoComplete="off"
                  />,
                ],
                [
                  "Schema",
                  <input
                    className={field}
                    value={schema}
                    onChange={(e) => setSchema(e.target.value)}
                    autoComplete="off"
                  />,
                ],
                [
                  "Password",
                  <input
                    className={field}
                    type="password"
                    value={password}
                    onChange={(e) => setPassword(e.target.value)}
                    placeholder={info.database.passwordSet ? "(set in env)" : "(empty)"}
                    autoComplete="off"
                  />,
                ],
                [
                  "Load sample data after wipe",
                  <label className="inline-flex items-center gap-2 text-sm">
                    <input
                      type="checkbox"
                      checked={withSeed}
                      onChange={(e) => setWithSeed(e.target.checked)}
                    />
                    Yes, include seed contacts
                  </label>,
                ],
              ]}
            />
            <table className="w-full border-collapse border-t border-line text-sm">
              <tbody>
                <ActionRow
                  label="Apply database updates"
                  description="Bring the database structure up to date with the app (safe for existing data)."
                  control={
                    <button
                      type="button"
                      className={btn}
                      disabled={busy}
                      onClick={() => run("Database updates applied", () => runMigrate())}
                    >
                      Apply updates
                    </button>
                  }
                />
                <ActionRow
                  label="Wipe and rebuild"
                  description="Deletes all data, recreates tables, optionally loads sample contacts."
                  control={
                    <button
                      type="button"
                      className={btnDanger}
                      disabled={busy}
                      onClick={() => {
                        if (!window.confirm("Wipe the database? This cannot be undone.")) return;
                        return run("Database rebuilt", () =>
                          resetDatabase({
                            confirm: true,
                            seed: withSeed,
                            database: dbName,
                            schema,
                            password,
                          }),
                        );
                      }}
                    >
                      Wipe & rebuild
                    </button>
                  }
                />
                <ActionRow
                  label="Download a backup"
                  description="Save a SQL snapshot you can keep or restore later."
                  control={
                    <button
                      type="button"
                      className={btn}
                      disabled={busy}
                      onClick={() => run("Backup downloaded", () => downloadBackup())}
                    >
                      Download
                    </button>
                  }
                />
                <ActionRow
                  label="Restore from a backup"
                  description="Upload a previously downloaded .sql file. Replaces current data."
                  control={
                    <label className={`${btn} cursor-pointer`}>
                      Upload file
                      <input
                        type="file"
                        accept=".sql,text/plain"
                        className="hidden"
                        disabled={busy}
                        onChange={async (e) => {
                          const f = e.target.files?.[0];
                          if (!f) return;
                          if (!window.confirm(`Restore from ${f.name}?`)) return;
                          const sql = await f.text();
                          await run("Restore finished", () => restoreBackup(sql));
                          e.target.value = "";
                        }}
                      />
                    </label>
                  }
                />
              </tbody>
            </table>
          </Panel>

          <Panel
            title="Data browser"
            hint="Starts Prisma Studio on demand behind this app — no separate :5555 port."
          >
            <table className="w-full border-collapse text-sm">
              <tbody>
                <ActionRow
                  label="Browse and edit rows"
                  description={
                    info.prismaStudio.running
                      ? "Data browser is running; opens in a new tab via /studio/."
                      : "First open starts it automatically; then proxied at /studio/."
                  }
                  control={
                    <button
                      type="button"
                      className={btn}
                      disabled={busy}
                      onClick={() =>
                        run("Data browser ready", async () => {
                          const r = await startStudio();
                          window.open(r.data.url || "/studio/", "_blank", "noopener,noreferrer");
                        })
                      }
                    >
                      Open browser
                    </button>
                  }
                />
              </tbody>
            </table>
          </Panel>
        </>
      )}
    </div>
  );
}

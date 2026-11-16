import { useEffect, useState } from "react";
import { Link } from "react-router-dom";
import { listContacts, type Contact } from "../api/contacts";

export function ContactListPage() {
  const [rows, setRows] = useState<Contact[]>([]);
  const [q, setQ] = useState("");
  const [err, setErr] = useState<string | null>(null);

  useEffect(() => {
    let cancelled = false;
    listContacts(q)
      .then((r) => {
        if (!cancelled) setRows(r.data);
      })
      .catch((e) => {
        if (!cancelled) setErr(String(e));
      });
    return () => {
      cancelled = true;
    };
  }, [q]);

  return (
    <div className="overflow-hidden rounded-lg border border-line bg-panel shadow-sm">
      <div className="border-b border-line bg-white/50 px-4 py-3">
        <p className="m-0 text-sm text-muted">Master data: Contact</p>
        <input
          className="mt-2 w-full rounded border border-line bg-white px-3 py-2 text-sm"
          placeholder="Search…"
          value={q}
          onChange={(e) => setQ(e.target.value)}
        />
      </div>
      {err && <p className="px-4 text-sm text-bad">{err}</p>}
      <table className="w-full border-collapse text-sm">
        <thead>
          <tr className="border-b border-line bg-white/40 text-left">
            <th className="px-4 py-2.5 font-medium text-muted">Name</th>
            <th className="px-4 py-2.5 font-medium text-muted">Type</th>
          </tr>
        </thead>
        <tbody>
          {rows.map((c) => (
            <tr key={c.id} className="border-b border-line/80 last:border-0">
              <td className="px-4 py-2.5">
                <Link to={`/contacts/${c.id}`}>{c.displayName}</Link>
              </td>
              <td className="px-4 py-2.5">{c.type}</td>
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}

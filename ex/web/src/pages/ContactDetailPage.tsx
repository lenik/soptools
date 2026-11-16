import { useEffect, useState } from "react";
import { Link, useParams } from "react-router-dom";
import { getContact, type Contact } from "../api/contacts";

export function ContactDetailPage() {
  const { id } = useParams();
  const [row, setRow] = useState<Contact | null>(null);
  const [err, setErr] = useState<string | null>(null);

  useEffect(() => {
    if (!id) return;
    getContact(id)
      .then((r) => setRow(r.data))
      .catch((e) => setErr(String(e)));
  }, [id]);

  if (err) return <p className="text-sm text-bad">{err}</p>;
  if (!row) return <p className="text-sm text-muted">Loading…</p>;

  return (
    <div className="overflow-hidden rounded-lg border border-line bg-panel px-4 py-4 shadow-sm">
      <p className="m-0 mb-3 text-sm">
        <Link to="/contacts">← Contacts</Link>
      </p>
      <h2 className="m-0 text-xl font-semibold">{row.displayName}</h2>
      <p className="mt-1 text-sm text-muted">{row.type}</p>
      {row.notes && <p className="text-sm">{row.notes}</p>}
      <h3 className="mt-4 mb-1 text-base font-semibold">Phones</h3>
      <ul className="m-0 list-disc pl-5 text-sm">
        {(row.phones ?? []).map((p, i) => (
          <li key={i}>
            {p.number}
            {p.primary ? " (primary)" : ""}
          </li>
        ))}
      </ul>
      <h3 className="mt-4 mb-1 text-base font-semibold">Emails</h3>
      <ul className="m-0 list-disc pl-5 text-sm">
        {(row.emails ?? []).map((e, i) => (
          <li key={i}>
            {e.address}
            {e.primary ? " (primary)" : ""}
          </li>
        ))}
      </ul>
    </div>
  );
}

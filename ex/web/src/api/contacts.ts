const API = "/api/v1";

export async function listContacts(q = "") {
  const url = new URL(`${API}/contacts`, window.location.origin);
  if (q) url.searchParams.set("q", q);
  url.searchParams.set("limit", "50");
  url.searchParams.set("offset", "0");
  const res = await fetch(url);
  if (!res.ok) throw new Error(`list failed ${res.status}`);
  return res.json() as Promise<{ data: Contact[]; meta: { total: number } }>;
}

export async function getContact(id: string) {
  const res = await fetch(`${API}/contacts/${id}`);
  if (!res.ok) throw new Error(`get failed ${res.status}`);
  return res.json() as Promise<{ data: Contact }>;
}

export async function getVersion(lang = "en") {
  const res = await fetch(`${API}/version?lang=${lang}`);
  if (!res.ok) throw new Error(`version failed ${res.status}`);
  return res.json() as Promise<{ data: { version: string; changelog: { version: string; entries: string[] }[] } }>;
}

export type Contact = {
  id: string;
  type: string;
  displayName: string;
  notes?: string | null;
  phones?: { number: string; primary: boolean }[];
  emails?: { address: string; primary: boolean }[];
};

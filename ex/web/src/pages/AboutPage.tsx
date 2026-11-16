import { useEffect, useState } from "react";
import { getVersion } from "../api/contacts";

type Lang = "en" | "zh_CN";

export function AboutPage() {
  const [lang, setLang] = useState<Lang>("zh_CN");
  const [version, setVersion] = useState("");
  const [entries, setEntries] = useState<string[]>([]);
  const [err, setErr] = useState<string | null>(null);

  useEffect(() => {
    setErr(null);
    getVersion(lang)
      .then((r) => {
        setVersion(r.data.version);
        setEntries(r.data.changelog[0]?.entries ?? []);
      })
      .catch((e) => setErr(String(e)));
  }, [lang]);

  return (
    <div className="overflow-hidden rounded-lg border border-line bg-panel shadow-sm">
      <div className="flex flex-wrap items-center justify-between gap-3 border-b border-line bg-white/50 px-4 py-3">
        <div>
          <h2 className="m-0 text-lg font-semibold">About</h2>
          <p className="m-0 mt-1 text-sm text-muted">Version {version || "…"}</p>
        </div>
        <div className="inline-flex rounded-md border border-line bg-white p-0.5 text-sm">
          <button
            type="button"
            className={
              lang === "zh_CN"
                ? "rounded px-3 py-1 bg-ink text-white"
                : "rounded px-3 py-1 text-muted"
            }
            onClick={() => setLang("zh_CN")}
          >
            中文
          </button>
          <button
            type="button"
            className={
              lang === "en"
                ? "rounded px-3 py-1 bg-ink text-white"
                : "rounded px-3 py-1 text-muted"
            }
            onClick={() => setLang("en")}
          >
            English
          </button>
        </div>
      </div>
      <div className="px-4 py-4">
        <h3 className="m-0 mb-2 text-base font-semibold">
          {lang === "zh_CN" ? "更新说明" : "Changelog"}
        </h3>
        {err && <p className="text-sm text-bad">{err}</p>}
        <ul className="m-0 list-disc space-y-2 pl-5 text-sm leading-relaxed">
          {entries.map((e, i) => (
            <li key={i}>{e}</li>
          ))}
        </ul>
      </div>
    </div>
  );
}

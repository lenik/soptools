# worldman suite

See [../README.md](../README.md) for layout and variant selection.

Each variant (`default`, `simple`, `zh_CN`, `ja`, …) holds locale/prompt bodies;
`common/` steps are always merged in (variant file with the same id wins).
Locale names are just variants; use `-l/--variant` (e.g. `sopwin -lsimple`) or
omit it to auto-pick from `LANG`.

Prompt markdown may use `${suitedir}` (suite root), `${sopdir}` (active
variant), `${projectdir}` — unresolved `${…}` stays literal.

Shared (not variant-specific):

- `common/` — shared steps (e.g. shell `004` ensure_layout)
- `webdesign/` — design notes referenced as `${suitedir}/webdesign`
- `themes/` — `catalog/*.md` (en + 中文), `index.html` demo (ui/web/token/erp),
  and `minor|vibe|country/{ui,token,web,erp}-palettes.mjs` with contrast-checked
  fg/bg pairs. Country packs cover zfr L2+L3 (Tier I–III). Step `004` copies
  into `sop/themes/`; step `011` may use **all** class sets by semantics.
  Web: Figma Make (`001a`→`004a`→`010a`) or Codex (`004a`→`007z`→`010z`).

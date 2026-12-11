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

Theming: new apps add npm **`vibe-themes`** plus **`vibe-themes-react`** or
**`vibe-themes-vue`** for the switcher in step `011`. Icon-only locale + theme
controls in chrome. Class sets: web / ui / token / erp / **biz**.

Web origin paths: Figma Make (`001a`→`004a`→`010a`) or Codex
(`004a`→`007z`→`010z`).

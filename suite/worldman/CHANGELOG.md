# WorldMan SOP changelog

Process pack version: see [`VERSION`](./VERSION) (`major.minor.patch`).  
Shipped projects pin the template they ran in `sop/template-version` (written
by step `010`). Use this file + [`RETROFIT-zh_CN.md`](./RETROFIT-zh_CN.md) to
self-iterate when the pack moves ahead.

## 2.11.0 — 2026-12-11

- Drop suite-shipped `themes/` attachment. New apps theme via npm
  **`vibe-themes`** (class sets: web / ui / token / erp / **biz**).
- `004` only ensures monorepo layout (no theme seeding).
- `011`: depend on `vibe-themes` plus **`vibe-themes-react`** /
  **`vibe-themes-vue`** for the theme switcher; icon-only **locale** +
  **theme** controls at header top-right or nav bottom-left.

## 2.10.0 — 2026-12-09

- Move shell step `004` to **`common/`** (always merged into every variant).
- Prompt markdown supports `${suitedir}` / `${sopdir}` / `${projectdir}`
  (unknown `${…}` left literal). `007z` (default + simple) points agents at
  `` `${suitedir}/webdesign` ``.
- `007z`: role as expert Figma web designer; emphasize polished look plus
  real text + media (Unsplash recommended).
- `007z`: before design, decide on demand whether the product is a
  viewport-locked app-shell SPA; record and stick to that model.

## 2.9.0 — 2026-12-09

- Add **`simple/`** variant: same step graph and gates as `default/`, with
  short English prompts. Select with `sopwin -lsimple` (or Config → Variant →
  Simple).

## 2.8.0 — 2026-12-09

- Shell step `004` reorganized into required `precheck()` / `main()` (via
  `sop_shell_entry`). Graph build runs `precheck` to set initial exclude
  (already-done `sop/`, or non–front-end project).

## 2.7.0 — 2026-12-09

- Replace bit **`doc-ready`** with enum **`docs-source`** (default `chatgpt`):
  - `chatgpt` — ChatGPT / chat `.get` steps (`Require-docs-source: chatgpt`)
  - `provided` — docs already on disk (excludes both chat and restore tracks)
  - `restore` — rebuild from repository evidence (code `*z` docs steps:
    `Require-docs-source: restore`)

## 2.6.0 — 2026-12-09

- Step `004`: **stop deleting `.git`**. Rename to `<origin-basename>.git`
  (from `git remote get-url origin`, else cwd name) and append `*.git` to root
  `.gitignore`. Retired `*.git` dirs stay at project root (not scooped into
  `web/`). Safer recovery of the export history while still blocking agent
  reset via the active repo.

## 2.5.0 — 2026-12-09

- Config bit **`doc-ready`** (default `false`): when on, all `chat` steps are
  excluded via `Require-None: doc-ready` (skip ChatGPT; keep code/figm tracks).
  Superseded by **`docs-source`** in 2.7.0.
- Chat / `.get` headers: move `Discard:` modelines to the top of the header
  block (before `Require-*` / `Save-As` / …).
- Step `004` early gates (in order): allow if `.figma/` exists; stop (ok) if
  `sop/` already exists; stop (exit 2) if root `package.json` is missing;
  otherwise allow scoop into `web/`.

## 2.4.0 — 2026-11-21

- Suite `schema.json` config: bits/enums drive step enablement via
  `Require-Any` / `Require-None` / `Require-<enum>` (not filename `<var>`).
- Figma path (`001a`, `010a`): `Require-Any: use-figma`; Codex path (`007z`,
  `010z`): `Require-None: use-figma`. Default bit `use-figma=true`.
- Requires sopwin Config menu (enums, bits, Reset to defaults).

## 2.3.0 — 2026-11-20

- Layout step **`005` → `004`**; Codex create moved **`001z` → `007z`** (build
  under `web/` after layout; use existing `sop/` PRD/TODO).
- Flow: Figma `001a`→`004a`→`010a`; Codex `004a`→`007z`→`010z`; `010` files
  declare `parent: 004a, 007z` → synthesized shared `hub1` (only hubs keep
  multi-parent; `010a`/`010z` reuse the same hub). Hub parents layout vertical.
- Step attribute `parent:` (short ids `001a`); default = prior seq all vars.
- `007z` stack default adds Tailwind; trim create-web fluff.

## 2.2.0 — 2026-11-20

- **`001` dual origin:** `001a.__figm.create_web.get` (Figma Make copy/paste)
  and `001z.__code.create_web.md` (Codex). Both take a **Web creation prompt**
  via `<input>`; Figma path no longer skips `001`.
- Wording: **Codex** (not “native AI”); `010z` renamed
  `organize_codex_web`. Pairing `001a`↔`010a`, `001z`↔`010z`.
- Requires sopwin: role `figm` + free-text `<input title="…">` interactions.

## 2.1.0 — 2026-11-20

- Native `001`: require a thin product brief (who / 3–7 screens / entities);
  explicit root allow/deny before scoop; directory **roles** not fixed paths;
  not SPA-mandated.
- Shared layout script renamed `005a._shell.ensure_layout.sh` (was
  `refactor_figma`); scoop contract documented in script comments.
- README / `010a` / `010z`: front-end roles language; theming applies to both
  origins; suite table lists `130`/`140`.
- `040a` chat seed de-Figma’d to match generic `040z` mock wording.

## 2.0.0 — 2026-11-20

- **Breaking renumber:** former layout step `000` → **`005`** (shared by
  Figma Make and native paths). Commit prefix `[sop005]`.
- **Native path:** new `001` code step creates the front-end at project root
  with rules **inline in the prompt** (exclude on Figma path; not SPA-mandated).
  Shared `005` scoops into `web/`; then `010z` organizes.
- **`010` select:** `010a` = Figma Make refactor (explicit Figma background);
  `010z` = organize native agent-built web. Optional `011a` still merges into
  `010a` only.
- README / CHECKPOINT / suite table / retrofit synced (default + zh_CN).
- AI-facing `.md` prompts use plain language (no SOP step-id / sopwin jargon);
  operator routing stays in README.
- Native `001`: front-end at project root (no `web/` yet; no side-file the next
  agent must discover; do not hard-require SPA). `001`/`010z`/`011`/`040z`/
  `080`/`150` avoid Figma jargon for AI; `011z` mirrors theming onto the native
  `010z` variant.

## 1.7.0 — 2026-11-13

- Tech stack flexibility: Fastify / Vite+React / Prisma / pnpm remain
  **defaults**, but step `020` owns technology choices in `sop/PRD.md`; steps
  `010` / `050`–`060` follow the PRD instead of re-imposing the defaults when
  the PRD (or clear repo evidence) picks compatible alternatives. README
  default + zh_CN synced.

## 1.6.0 — 2026-11-09

- Document module `name`: strip non-alphanumerics from the project codename
  and lowercase (`CM-Ballet` → `cmballet`). `portBase` = `naan -pwm <name>`
  / `wm port -n <name>` (fix obsolete `naac` wording); do not invent ports.
  README + `020` / `050` + retrofit.

## 1.5.0 — 2026-11-09

- Step `010`: replace default web tab title `Figma Make App` with
  `{Family} | {Code} | {Title}` (e.g. `ClassMate | CM-Ballet | ClassMate Ballet`)
  via `index.html` / Vite `figma:title` / `worldman.json` `"title"`; `150`
  audits the same.

## 1.4.0 — 2026-11-09

- Step `010`: drop package-manager lockfiles from git (`pnpm-lock.yaml`,
  `package-lock.json`, `yarn.lock`) — ignore + `git rm --cached`; WorldMan
  does not want lockfiles in the repo.

## 1.3.0 — 2026-11-09

- Require suite `CHANGELOG.md` alongside `VERSION`; document bump policy in
  `.cursor/rules/suite-sop.mdc`.
- Step `010`: write `sop/template-version` (`suite=worldman`, `version=…`) so
  later pack upgrades can be diffed against this changelog / retrofit list.

## 1.2.1 — 2026-11-09

- Add `RETROFIT-zh_CN.md` hand-out checklist for already-shipped projects.

## 1.2.0 — 2026-11-09

- Fonts: Google Fonts / gstatic via `http://localhost:8118`; reuse same-name
  faces from `$HOME/.cache/fonts` or `/usr/share/fonts`; otherwise download
  originals into `web/assets/fonts/` and
  `$HOME/.cache/fonts/{truetype|opentype|woff}/…`.
- E2E / API tests must tear down created rows; step `140` cleans residual
  shared-DB test pollution after the suite.
- Suite `VERSION` format fixed to `major.minor.patch`.

## 1.1.0 — 2026-11-09

- Design fidelity: `sop/design-inventory.md` before refactor; `figma-archive/`;
  evolving `[sopNNN]` commits (`CHECKPOINT.md`).
- Theme hard contract: Figma colors as theme id `default` (boot default);
  stock packs switcher-only; typography out of scope; `sop/theme-default.md`.
- Seed: extraction preferred; `sop/seed-coverage.md` with status / media↔text /
  Discrepancy log (`figma-suspect`, …); `080` gate before deleting mocks.
- Root `package.json` / `pnpm-workspace`: `dev:*`, `db:*`, `e2e`; keep
  `db:generate` only (no root `prisma:generate`); `db:migrate` (deploy) ≠
  `db:migrate:dev`.
- Step `050`: document output `sop/Backend implementation prompt.md` for
  chat and code tracks (`060` Checkout).
- sopwin: suite badge `[icon] name version` (suite icons under
  `assets/icons/suite/`).
- zh_CN: fluent retranslation of all step prose.

## 1.0.0 — earlier

- Initial WorldMan multi-locale SOP layout under `suite/worldman/` with
  Figma→`web/` flow, chat/code tracks, Prisma/seed/backend/e2e sequence, and
  optional `011` theming via `extend: previous`.

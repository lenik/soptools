# WorldMan project workflow SOP

This archive is the default SOP for building a **WorldMan** module (webapp with `backend/`, `web/`, optional `mobile/`, and e2e tests). Web may come from **Figma Make** (`001a` figm) or **Codex** (`007z` code under `web/` after shared layout `004`). Matching `010` variants join via `parent: 004a, 007z`. Steps are independently reusable prompt/command files.

## Naming convention

```text
<seq><variant>.<_padded_role>.<title>.(md|sh|get)
```

Examples:

```text
001a.__figm.create_web.get
004a._shell.ensure_layout.sh
007z.__code.create_web.md
010a.__code.refactor_web.md
010z.__code.organize_codex_web.md
020a.__chat.create_prd.get
020z.__code.create_prd.md
050z.__code.prepare_backend_implementation.md
```

Sequence (`seq`): three-digit order key shared by branch alternatives (for example `020`).

Variant:

- `a` — default / preferred branch choice
- `z` — optional / alternative branch choice

### Web origin (Figma Make vs Codex)

| Path | Early steps | `010` |
|------|-------------|-------|
| **Figma Make** | `001a` (`figm`) Web creation prompt → export at root → shared `004` layout | `010a` refactor (+ optional `011a`); exclude `007z` |
| **Codex** | shared `004` layout (sop/ ready) → `007z` create under **`web/`** (prompt + standards) | `010z` organize (+ optional `011z`); exclude `001a` |

Step `004` is **shared**. `010` declares `parent: 004a, 007z` (graph join hub when both are present). Optional theming `011a`/`011z` merges into the matching `010` variant. Role names: `chat` ≈ ChatGPT, `code` ≈ Codex, `figm` ≈ Figma Make.

Roles (leading underscores are visual padding for `ls` alignment and are ignored):

- `shell` — shell/project operation (prefer executable `*.sh` steps)
- `chat` — ChatGPT-style copy/paste (extension `.get`)
- `figm` — Figma Make copy/paste (extension `.get`)
- `code` — Codex / coding-agent implementation step

Shell steps use extension `.sh` (code-first, documentation in comments). They
begin with `. sop-script`, define `precheck()` / `main()`, and end with
`sop_shell_entry "$@"`. `precheck` returns `0` to run or nonzero to skip
(graph build uses it for initial exclude). `sopwin` sets `cwd` = project dir
and exports `PATH` (including `<pkgdatadir>/extension/bash`),
`SOP_PROJECT_DIR`, `SOP_DIR`, `SOP_STEP_ID`, `SOP_LOGLEVEL`, `LOGLEVEL`,
`SOP_PROGRESS_FIFO`, and `SOP_SHELL_MODE` (`run` / `precheck`). A running
script reports **its own** progress with `set_progress 10%` (or `30.78%`) —
not the overall SOP session progress. Code prompt steps remain Markdown
(`.md`). Bodies sent to the coding agent use **plain task language** (what to
build/fix in the repo) — do not rely on the model knowing SOP step ids,
sopwin, or pack routing; keep that in this README.

Markdown / `.get` steps may start with an optional YAML frontmatter block:

```text
---
extend: previous
---
```

- `extend: previous` / `extend: next` — absorb this step into the previous/next step of the **same type** (`role` + extension, e.g. both `code` + `.md`). Type mismatch is ignored. The graph shows one merged node (the anchor); prompt bodies are concatenated with the YAML header removed. Example: when `011` is included, `extend: previous` merges it into `010` as a single step.

Chat steps use extension `.get`. They begin with optional RFC822-style headers (names case-insensitive), then a blank line, then the prompt body. Use `Discard:` for editor modelines and other ignored lines.

```text
Discard: -*- mode: markdown -*-
Discard: vim: set ft=markdown :
Require-docs-source: chatgpt
Save-As: sop/PRD.md
File-Link: inode
Parse: multi-parts
Interaction: none
Append-To: sop/TUC.md from TUC*.md (delete)

# prompt title
...
```

- `Save-As` — also write/link the saved response to this project-relative path (parent dirs created automatically). If the pasted response is empty, Save-As uses downloaded attachments instead (`file.ext` → `file1.ext`, `file2.ext`, … when multiple).
- `File-Link` — `default`/`auto` (inode on ext2/3/4, otherwise copy), `none` (copy), `inode` (hard link), or `sym` (symlink)
- `Parse` — comma-separated formats; currently `multi-parts` splits a multi-part response into `partNN` files under `sop/<seq>/`
- `Interaction` — `none` (default: save only) or `select` (show rendered response / part picker after save)
- `Append-To` — `dest from Pattern [(delete)]`; when a dropped/staged attachment matches `Pattern` (e.g. `TUC*.md`), merge it into `dest` on Accept; `(delete)` removes the source file
- Body markup — `<select title="…">` / `<option>…` (choose one before run); `<optional title="…">…</optional>` (yes/no include before run); `<input title="…">…</input>` (multiline free text before run; inner text is the default); `\response` expands to the nearest prior chat response; `${suitedir}` / `${sopdir}` / `${projectdir}` expand on clipboard/agent (unknown `${…}` stays literal)
- YAML / shell `# parent:` — short ids (`001a`, `004a`) listing graph parents; default = all variants of the previous seq. A step listing **multiple** parents is rewritten to a shared **join hub** (`hub1`…; same parent set → reuse). Only hubs keep multi-parent; steps keep a single parent. Hub parents are laid out **vertically**; the hub fans out to each child.

- `Discard` — ignored by sopwin (editor modelines, notes, …). Put modelines at the
  **top** of the header block.
- `Require-Any` / `Require-None` / `Require-<enum>` — suite `schema.json` config
  gates. Docs drafting uses enum **docs-source** (default `chatgpt`): chat
  `.get` steps require `chatgpt`; code `*z` restore steps require `restore`;
  `provided` excludes both (docs already on disk).
When a chat step runs, sopwin invokes the `chat` agent from `sop/AGENTS`
(default: `sopwin sopdlg --paste`). The agent is a pseudo-agent dialog: it copies
the prompt, captures the reply, applies `Save-As` / `Append-To` on Accept, and
stores responses under `sop/<seq>/` (leading zeros stripped from `seq`). Bodies
may use `\response` and `<select>` interactions before the agent runs.

## WorldMan architecture

WorldMan modules behave like lightweight microservices:

- Each app can run **fully independently**, or **integrate** with peer apps.
- Standalone mode: the app owns a **simple local definition** of shared basics (user, contact, …). A general business app usually only needs contact name + phone in its own small table.
- Integrated mode: the same logical entity becomes an **opaque reference** (cuid2 id) resolved through the peer app’s API — not a database foreign key into another module’s schema. A dedicated contact app may model contacts far more completely; consumers still only store the reference they need.
- Master-data primary keys use **`cuid(2)`** so ids remain stable across standalone and integrated deployments.

Standard package layout (directory roles stay stable; **runtime stack follows the PRD**):

```text
prisma/            # schema, migrations, seed (cuid2 ids) — or PRD-chosen ORM/data layer
backend/           # API service — default Fastify + TypeScript, /api/v1
web/               # front-end — default Vite + React (not SPA-mandated)
web-e2e/           # browser e2e — default Playwright
mobile/            # optional Expo / mobile-web
mobile-e2e/        # optional
sop/               # working PRD, TODO, TUC/NTC/ECS during build/refactor
docs/              # as-built docs (api.md, …)
docker/            # images customized from zephyr-docker
i-local/           # built-in single-node docker local instance + flavor shortcuts
i-medium/          # built-in small/medium docker compose cluster + flavor shortcuts
worldman.json      # name, portBase, masterData, references, …
```

**Tech selection:** defaults above are the usual WorldMan starting point. Step `020`
records backend / web / ORM / package-manager choices in `sop/PRD.md`. Later steps
(`010`, `050`–`080`, e2e) **follow the PRD** — do not force Fastify, Vite, React,
Prisma, or pnpm when the PRD deliberately picks equivalents that still fit the
layout and port/identity contracts.

### Project `sop/` workspace

During complex build/refactor work, keep living working documents under `<projectdir>/sop/`:

- `status` — current workflow state; `location=` is the active step id (auto-updated; resumed on open)
- `template-version` — `suite=` + `version=` pin of the WorldMan pack used (written in `010`; compare to suite `CHANGELOG.md` / `RETROFIT-zh_CN.md` on upgrades)
- `TODO.md` — task list; sync item status as build/refactor progresses
- `PRD.md` — product requirements (authoritative during construction)
- `TUC.md` — test use-case reference set
- `NTC.md` — negative / anti test cases
- `ECS.md` — edge-case scenarios
- `design-inventory.md` — UI baseline (routes, tabs, chrome, mock sources); written in `010` **before** structural work; later steps must not silently drop entries
- `seed-coverage.md` — mock/demo → `prisma/seed.ts` parity matrix + discrepancy log; written in `040`, gated in `080`
- `theme-default.md` — theme `default` token map + unchanged fonts; written when `011` is included (either web origin)
- `figma-archive/` — Figma path: lightweight export scaffolding preserved by `004` (`.figma`, `src/imports`, agent docs). The **canonical Figma original** lives outside this product tree for parallel reference; on Figma runs `004` renames `.git` → `<origin-basename>.git` and adds `*.git` to `.gitignore` so agents cannot reset via the active repo (prior git dir kept on disk).

When the user supplies a complex prompt, extract or construct candidate tests promptly into `TUC.md`, `NTC.md`, and `ECS.md`. Later Playwright e2e work and tool/support-class extraction should use these `sop/` documents as input.

### Design fidelity

- **Figma Make (`001a` → `004a` → `010a`)** — the export is the visual and navigational baseline, not disposable scaffolding. Figma owns its own rules; WorldMan standards apply mainly in `010a`.
- **Codex (`004a` → `007z` → `010z`)** — inventory (+ `007z` authoring standards) is the baseline; no Figma archive.

Hard rules for all steps after `004`:

1. **Inventory first** — step `010` must write `sop/design-inventory.md` *before* splitting files or moving routes. List every route, every tabbed/tabular surface, primary chrome, dialogs/sheets, mock/demo data sources with approximate row/entity counts, and **typography / font stacks**.
2. **No silent drops** — removing or merging a listed route, tab, table column set, or dialog requires updating the inventory with an explicit reason. “Cleanup”, “simplify”, or “not in PRD yet” is not enough by itself.
3. **PRD follows UI structure** — `sop/design-inventory.md` outranks speculative “noise” filtering for navigational structure. Dead scaffold controls may be demoted only when the inventory itself marks them `dead`/`scaffold`.
4. **Mocks survive until seed parity** — do not replace demo data with empty API responses. Step `040` prefers mechanical extraction from `web/` mocks; write a seed **Discrepancy log** when seed and the design baseline diverge (including `figma-suspect` when mocks look wrong); step `080` must recheck `sop/seed-coverage.md` (including media↔text pairs) before deleting mocks.
5. **Theming via `vibe-themes`; `default` = product look** — optional `011`
   adds `vibe-themes` plus `vibe-themes-react` or `vibe-themes-vue` for the
   switcher, maps live UI colors to theme id `default`, and places icon-only
   locale+theme controls (header top-right or nav bottom-left). Stock packs
   are switcher-only. Document mapping in `sop/theme-default.md`.

### `web/` directory roles

These are **roles**, not mandatory path names. Under the **default** Vite + React
tree they often map to `web/src/pages|features|components|…`. If the PRD chooses
another front-end stack, keep the same roles under idiomatic paths (do not
mandate SPA; App Router `app/` may own the route boundary):

| Role | Typical default path | Meaning |
|------|----------------------|---------|
| Route boundary | `pages/` | One module per navigable screen for the router and route-smoke tests |
| Feature modules | `features/` | Page-specific UI, state, and domain chunks |
| Shared UI | `components/` | Reusable UI across routes/features |
| Shared support | `hooks/`, `services/`, `lib/` | Shared non-visual support |

Thin route-boundary re-exports are allowed **only** when the real page body lives under a feature module. Do **not** leave route entries as empty re-exports of full page implementations dumped under shared UI.

### SOP-driven commits

See [`CHECKPOINT.md`](./CHECKPOINT.md). Commit **as work evolves** inside a step
(not one dump at the end). SOP-driven subjects start with `[sopNNN]` (the active
step sequence, e.g. `[sop010]`, `[sop200]`).

Deploy options: run processes directly, reverse-proxy with Apache/Nginx, or containerize (bridge or published ports).

## Module `name` (required)

`worldman.json` → `"name"` is the **port / module id**, not the display title.

Derive it from the project **codename** (usually the project-root directory
basename — the same **Code** used in the document title, e.g. `CM-Ballet`):

1. Take the codename string.
2. Remove every character that is not ASCII letter or digit (`A–Z` `a–z` `0–9`).
3. Lowercase the rest.

Examples:

| Codename (directory / Code) | `name` |
|------------------------|--------|
| `CM-Ballet` | `cmballet` |
| `CM-Makeup` | `cmmakeup` |
| `CM_Aesthetics` | `cmaesthetics` |

Use this `name` everywhere a WorldMan id is required (`worldman.json` `"name"`,
`wm port -n …`, schema/db short ids when they follow the same convention).
Do **not** invent hyphenated forms (`classmate-ballet`), spaced titles, or
family-prefixed slugs unless the **codename itself** already is that string.

`"title"` stays human-readable (e.g. `ClassMate Ballet`); document `<title>`
uses `{Family} | {Code} | {Title}` (step `010`).

## Port allocation

Compute the module’s base port `N` with the derived `name`:

```bash
wm port -n cmballet
# same hash:
naan -pwm cmballet
```

(`wm port -n` / `worldman port -n` run `naan -pwm <name>`.)

`N` is in `0..1999` (`naan` profile `wm`: SHA-1 mod 2000). Write it to
`worldman.json` → `"portBase"`. Override only with an explicit operator choice
(`wm port NUM` / `-p`); **do not invent** a random `portBase`.

Rule: for every HTTP listen port `P`, the matching HTTPS port is `P+1`, except the classic bridge web pair `80`/`443`.

| Service    | Direct HTTP | Direct HTTPS | Apache / published HTTP | Apache / published HTTPS | Bridge (container internal) |
|------------|-------------|--------------|-------------------------|--------------------------|-----------------------------|
| backend    | `2000+N`    | `2001+N`     | `6000+N`                | `6001+N`                 | `3000` / `3001`             |
| web        | `4000+N`    | `4001+N`     | `8000+N`                | `8001+N`                 | `80` / `443`                |
| mobile-web | `14000+N`   | `14001+N`    | `18000+N`               | `18001+N`                | `9000` / `9001`             |

Do not leave unrelated default listen ports (`5173`, …) in committed source.

## Design choices in this SOP

- **Web origin:** Figma Make (`001a` → `004a` → `010a`) or Codex (`004a` → `007z` → `010z`). Step `004` is shared; `010` joins `004a`/`007z`.
- **Figma path:** `001a` (`figm`) copies the prompt for Figma Make; operator returns an export at project root; `004` lays it under `web/`; soft scaffolding may land under `sop/figma-archive/`; the **canonical Figma original is kept outside** this tree. On Figma runs `004` **renames `.git` → `<origin-basename>.git`** (gitignore `*.git`) so agents cannot reset to the raw export through the active repo.
- **Codex path:** `004` prepares monorepo + `sop/`; `007z` creates the front-end under `web/` (standards + prompt + Tailwind default); `010z` (+ optional `011z`) organizes.
- Design fidelity beats opportunistic cleanup: inventory (`010`) → respect in PRD/schema/seed/integrate → final audit (`150`) against the same inventory. Prefer inventory + route/tab smoke over expensive visual-regression / screenshot gates (token cost).
- SOP-driven git commits (`CHECKPOINT.md`) happen continuously during each step, prefixed `[sopNNN]`, so evolution stays bisectable.
- Step `011` (theming) is optional content attached with `extend: previous`: when included, **sopwin merges it into the matching `010` variant (`010a`/`010z`) as one graph step**. Do not drop `extend` to invent a separate node — the visible **SOP step count is part of the product contract** and must not change casually (no ad-hoc add/remove of seq numbers when refining the pack).
- Chat (`*.get`) vs Code (`*.md`) tracks for the same seq are **alternatives**: at runtime pick **one**. Use Chat while conversation context is available; switch to Code when the project was advanced by another path, earlier steps cannot be replayed, and Chat context is gone. Do not run both tracks for the same seq in one build. (`010a`/`010z` is the web-origin select at `010`; exclude `001a` or `007z` for the unused path.)
- `schema.prisma` and `seed.ts` are generated separately to avoid output-length pressure and to let seed generation pressure-test the domain model.
- Seed prefers **extracting** web demo / mock data over inventing new demo rows; keep media↔text pairs; log discrepancies (`matched` / `seed-enriched` / `figma-suspect` / …) instead of silently “fixing” or replacing the demo set; seed generation must not silently rewrite the schema.
- Step `011` (when included) depends on `vibe-themes`, boots theme `default`,
  and ships icon-only locale + theme switchers; stock packs never become first
  paint.
- Seed may optionally request amends when it can run after the backend prompt (`050`): `prisma/request-for-refactor.md` and/or `sop/Backend amends.md` (via `<optional>`). Step `060` merges both and deletes the request files.
- Cross-module references are scalar cuid2 fields + API lookups, not cross-database FKs, unless explicitly required.
- Working construction docs live under `sop/` (`PRD.md`, `TODO.md`, `TUC.md`, `NTC.md`, `ECS.md`, `design-inventory.md`, `seed-coverage.md`, `theme-default.md`); keep them updated during build/refactor.
- Root `package.json` (from step `010`) owns operator scripts: `dev` / `dev:*`, `db:generate`, `db:migrate` (= deploy), `db:migrate:dev`, `db:seed`, `e2e`. Prefer `db:*` over duplicate `prisma:*` root aliases.
- Suite process version is `suite/worldman/VERSION` as **`major.minor.patch`**, with history in `suite/worldman/CHANGELOG.md`. Any edit to this SOP pack must bump VERSION **and** update the changelog in the same change (see `suite/README.md` and `.cursor/rules/suite-sop.mdc`). Step `010` pins the version into the app as `sop/template-version`.
- Localizing demo assets: Google / Google Fonts / gstatic / Facebook CDNs and similar **must** go through the local HTTP proxy `http://localhost:8118`. Fonts: reuse same-name faces from `$HOME/.cache/fonts` or `/usr/share/fonts` when present; otherwise download the original file into both `web/assets/fonts/` and `$HOME/.cache/fonts/{truetype|opentype|woff}/…` — never substitute another typeface because the CDN failed.
- Backend API tests and Playwright E2E must tear down rows they create; step `140` also cleans residual test pollution from the shared DB after the suite run.
- `web-e2e/workflows.md` is generated late so it can synthesize `sop/` PRD/TUC/NTC/ECS, schema, seed scenarios, and backend design.
- `docs/api.md` is written after backend implementation/integration as the as-built API contract.
- Playwright coverage proceeds from route smoke → workflow → interactive-control audit → cross-artifact coverage audit; route smoke must cover every non-dropped route in `design-inventory.md`.

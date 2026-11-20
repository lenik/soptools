# SOP suites

Shipped SOP packs live under `suite/<name>/<branch>/`.

Each suite root carries:

```text
suite/<name>/
    VERSION          # process semver: major.minor.patch (e.g. 1.3.0)
    CHANGELOG.md     # process history for retrofit / self-iteration
    default/ …       # language branches
```

### Suite `VERSION` + `CHANGELOG.md` policy

- Format is always **`major.minor.patch`** (three numeric components).
- This versions the **SOP process pack** (steps/prompts/scripts), not the
  soptools Debian package and not a customer app built with the pack.
- **Every change** to that suite’s process files (`default/`, locale branches,
  `RETROFIT*.md`, shared attachments agents follow, …) **must**, in the **same
  commit**:
  1. **Bump `VERSION`**
     - **patch** — wording/clarity, translation sync, typo/doc-only
     - **minor** — new/changed step behavior, new gates, new required artifacts
     - **major** — breaking step renumbering or incompatible contract changes
  2. **Update `CHANGELOG.md`** with bullets for that version (enough for
     shipped projects to self-iterate).
- Cursor rule: `.cursor/rules/suite-sop.mdc` (always apply).
- sopwin’s status bar shows `[icon] <name> <version>` (e.g. `worldman 1.3.0`).
- WorldMan step `010` writes the pin into the app as `sop/template-version`.

Suite icons (Tabler outline SVGs) live in `assets/icons/suite/<name>.svg`;
the Meson build rasterizes 32×32 PNGs into the build dir / install prefix
(`…/soptools/icons/suite/`).

## worldman

Guided construction of a **WorldMan** module (web + backend + optional mobile)
from Figma Make **or** a native agent-built web (shared `005`; `010` variants).

```text
suite/worldman/
    VERSION           # process semver major.minor.patch
    CHANGELOG.md      # process history
    RETROFIT-zh_CN.md # checklist for already-shipped projects (hand-out)
    RETROFIT.md       # pointer / EN stub
    default/          # English prompts and scripts
    zh_CN/            # Simplified Chinese
    themes/           # catalog/ + minor|vibe|country/*.mjs → $PROJECT/sop/themes/ in 005
```

Already-built apps: use [`worldman/RETROFIT-zh_CN.md`](./worldman/RETROFIT-zh_CN.md)
as the distribution checklist (do not require a full SOP replay).

Rough coverage (same step ids across branches):

| Seq | Role | Purpose |
|-----|------|---------|
| 001 | codex | **Native only:** create front-end at project root (rules inline in the prompt) |
| 005 | shell | **Shared** layout: scoop app into `web/` + parent dirs (Figma archive when export); seed `sop/themes/`; `[sop005]` |
| 010 | codex | **Select:** `a` refactor export web **or** `z` organize agent-built web; inventory; root scripts; `[sop010]` |
| 011 | codex | Optional theming (`extend: previous` → merges into matching `010` variant: `011a`/`011z`) |
| 020 | gpt/codex | PRD (inventory-backed UI structure) |
| 030–040 | gpt/codex | Prisma schema + seed (mock extraction + `seed-coverage.md`) |
| 050–070 | gpt/codex | Backend design / implement / API tests |
| 080–090 | codex | Web↔backend integrate (seed-coverage gate); API docs |
| 100 | gpt/codex | Author `web-e2e/workflows.md` |
| 110–120 | codex | Route smoke + workflow Playwright (120 also merges TUC/NTC/ECS/TODO) |
| 150 | codex | Final coverage audit (inventory + seed + e2e) |

Branch selection: `sopwin` picks `default` / `zh_CN` / `ja` from `LANG` (or
`LC_ALL` / `LC_MESSAGES`). Override with `-S/--sop-dir`, or choose suite with
`-s/--suite` (default `worldman`). GUI **View → Language** switches branches
within the current suite.

## vrischika

Guided **game vertical slice** construction from Vrischika templates (`vsk`).

```text
suite/vrischika/
    default/
    zh_CN/
    catalog.md
```

Design artifacts land in the game project under `sop/GDD.md`,
`sop/GDD-zh_CN.md`, `sop/TDD.md`, `sop/ADD.md`.


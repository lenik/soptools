# soptools

`soptools` is a guided **Standard Operating Procedure (SOP)** runner for project
construction. It loads a directory of step files, walks you through shell
scripts, AI prompt capture (`.get`), and Code implementation prompts, and
tracks branch choices and progress in a wxWidgets GUI (`sopwin`) or a console
session.

The default SOP suite builds a **WorldMan** module (web + backend + optional
mobile) from Figma Make **or** Codex (`001a` / `004` / `007z`; `010` variants).
Localized branches ship for English (`default`),
Simplified Chinese (`zh_CN`), and Japanese (`ja`).

## Features

- **SOP suites** — ordered Markdown / shell / chat steps under
  `suite/<name>/<branch>/` with branching (`a` / `z`) and roles
  (`shell`, `chat`, `code`, `figm`) — legacy `gpt` / `codex` / `figma` slugs
  still parse
- **GUI (`sopwin`)** — workflow graph, step preview, Use… / Open… / Make /
  Execute·Get·Code / Run / Pause / Stop / Exit, detachable graph & log panes,
  status bar feedback
- **Commands** — `open` (default), `run`, `sopdlg` (`copydlg` alias), `edit`,
  `version`
- **AGENTS** — `<project>/sop/AGENTS` maps roles to external cmdlines; default
  chat/code agents are `sopwin sopdlg` (forked pseudo-agent; main window stays
  up, busy-gated)
- **Chat `.get` flow** — agent copies prompt / captures response; Save-As,
  Append-To (drop-match merge), multi-part parse, optional post-save select
  render
- **Markdown interactions** — `\response` (nearest prior chat output),
  `<select>` option dialogs, `<optional>` include/skip, and `<input>` free-text
  before a step runs; YAML/`# parent:` short-ids (multi-parent → reusable join
  hub; only hubs keep multiple parents)
- **Shell steps** — run with project cwd, enriched `PATH`, progress FIFO for the
  gauge
- **Persistence** — workflow location and exclusions under project `sop/status`
- **Variant** — `-l/--variant` selects a suite subdirectory; when omitted,
  locale picks `default` / `zh_CN` / `ja`. **Config → Variant** switches within
  the current suite (locale is just another variant). `common/` steps always
  merge in. Prompt `${suitedir}` / `${sopdir}` / `${projectdir}` expand for
  clipboard/agent (unknown `${…}` stays literal)
- **Origin** — `-o/--origin` sets the start / Home-reset step; Win+Shift+Home
  resets the process there
- **SOP editor** — `sopwin edit SOPDIR` authoring UI for suite-style step files

## SOP suites

Packs live under `suite/`. See [`suite/README.md`](suite/README.md).

### worldman

Guided WorldMan module construction from a Figma export (full prose).
Short-prompt English: `sopwin -lsimple …`.

```text
suite/worldman/
    common/     # always loaded (e.g. shell 004)
    default/    # English (full prose)
    simple/     # English (short prompts)
    zh_CN/      # Simplified Chinese
    ja/         # Japanese
    themes/     # catalog/ + minor|vibe|country palettes → sop/themes/ in 000
    webdesign/  # shared design notes (${suitedir}/webdesign)
```

Approximate content (same step ids in every variant): Figma layout refactor +
seed `sop/themes/` (000), web refactor + asset localization (010), semantic
theming from grouped web palettes + switcher (011), PRD (020), Prisma schema/seed
(030–040), backend design/implement/tests (050–070), web integration + API docs
(080–090), E2E workflows (100), smoke/Playwright (110–120; **120 merges**
scattered `TUC`/`NTC`/`ECS`/`TODO` and revises workflows), final audit (150).

## Requirements

- C++17 toolchain, Meson, Ninja
- wxWidgets 3.2 (GTK) development packages
- pkg-config, gettext, asciidoctor
- Linux with a display for GUI (or use `--console`)

## Build

```bash
sudo apt install meson ninja-build g++ pkg-config asciidoctor \
  wx3.2-headers libwxgtk3.2-dev libglib2.0-dev libx11-dev gettext

meson setup build
meson compile -C build
meson test -C build
```

The GUI binary is `build/sopwin` (also installed as `soptools` / `sopwin`
depending on packaging).

Stage-install for packaging checks:

```bash
DESTDIR=$PWD/stage meson install -C build
```

### Live development symlinks

Point the install prefix at this tree without packaging:

```bash
ninja -C build install-symlinks
# …
ninja -C build uninstall-symlinks
```

Links `sopwin`, man pages, bash completion, `suite/`, and `extension/` under
the configured prefix (default `/usr`) back to the source / build tree. Useful
when editing SOP packs and re-running `sopwin` immediately.

## Usage

```bash
sopwin [OPTIONS] [PROJECTDIR]
# or, when installed as soptools:
soptools [OPTIONS] [PROJECTDIR]
```

| Option | Meaning |
|--------|---------|
| `-s, --suite NAME` | Suite under `suite/` (default: `worldman`) |
| `-l, --variant NAME` | Variant under the suite (`simple`, `zh_CN`, …); default from LANG |
| `-o, --origin STEP` | Start / Home-reset at step (`020`, `20`, `020a`, …) |
| `-S, --sop-dir DIR` | Explicit SOP directory (overrides suite / variant) |
| `-g, --gui` | Force GUI |
| `-c, --console` | Console only |
| `-C, --chdir DIR` | Explicit project directory (no parent-`.git` walk) |
| `-v` / `-q` | More / less logging |
| `-h` / `--version` | Help / version |

When `-l` is omitted, variant (`default` / `zh_CN` / `ja`) comes from `LANG` /
`LC_ALL` / `LC_MESSAGES` unless `-S` is set.

Examples:

```bash
# Suite worldman; variant from LANG (e.g. en_US → default)
./build/sopwin -C ~/src/my-app

# Short-prompt English variant
./build/sopwin -lsimple -C ~/src/my-app

# Force Simplified Chinese variant
./build/sopwin -lzh_CN -C ~/src/my-app

# Explicit directory
./build/sopwin -S suite/worldman/ja -c -C ~/src/my-app
```

In the GUI, **Config → Variant** switches `default` / `simple` / `zh_CN` / `ja`
within the current suite (reloads steps; project config is keyed as
`<suite>-<variant>`). **Win+Shift+Home** resets the process to `-o` origin
(or the first step).

### Keyboard (GUI)

| Key | Action |
|-----|--------|
| `Alt+F` / `Alt+P` / `Alt+V` / `Alt+H` | Open File / Procedure / View / Help |
| `Ctrl+O` / `Ctrl+S` | Open… (project) / Save status |
| `Ctrl+U` | Use… (open SOP directory) |
| `F7` / `F8` / `F9` | Back / Make / Pause |
| `F5` | Run auto-run |
| `Ctrl+Enter` | Execute / Get / Code current step |
| Procedure → **Batch mode** | Quiet Make: no dialogs; desktop notifications. Code copies prompt; chat drops files in `/tmp/incoming` then Make again |
| `Win+Shift+F8` | Global Make (system-wide; quiet if Batch on) |
| `Win+Shift+F7` | Global Back (system-wide; notifies) |
| `F2` / `Ctrl+;` | Toggle graph / loggings |
| `Ctrl+D` / `Ctrl+H` | Design mode / Reveal hidden |
| `Ctrl+E` / `Ctrl+I` | Show excluded / Show ignored |
| `F1` | Shortcuts dialog |
| Graph: wheel | Pan vertically |
| Graph: `Ctrl+wheel` | Zoom |

## SOP file naming

```text
<seq><variant>.<_padded_role>.<title>.(md|sh|get)
```

Examples: `004a._shell.ensure_layout.sh`, `020a.__chat.create_prd.get`,
`060a.__code.implement_backend.md`.

- **seq** — three-digit order key shared by branch alternatives
- **variant** — `a` default, `z` optional alternative
- **role** — leading underscores are padding; effective role is `shell` / `chat` /
  `code` / `figm` (aliases: `gpt`, `codex`, `figma`)

See each branch’s `README.md` under `suite/worldman/{default,zh_CN,ja}/` for
WorldMan architecture, chat `.get` headers (`Save-As`, `Parse`, `Append-To`,
`Interaction`, …), and
shell progress helpers.

## Project layout under the target app

While running, sopwin uses / writes:

```text
<project>/
  sop/
    status          # location=, exclusions, branch choices (auto-saved)
    AGENTS          # optional role → agent cmdline map
    <seq>/          # chat responses, parts, downloads, agent prompt/response
    TODO.md …       # working docs created by later SOP steps
  …                 # backend/, web/, prisma/, … as the SOP creates them
```

Legacy status files under `.config/sopwin/` are still readable.

## Shell step environment

Shell steps typically start with `. sop-script`. They must define:

- `precheck()` — condition to exec; return `0` = ok to run, nonzero = don’t
  run (graph build uses this for the initial exclude state)
- `main()` — the work to perform
- end with `sop_shell_entry "$@"`

sopwin runs them with:

- cwd = project directory
- `PATH` including `<prefix>/share/soptools/extension/bash` (or source
  `extension/bash`)
- `SOP_PROJECT_DIR`, `SOP_DIR`, `SOP_STEP_ID`, `SOP_LOGLEVEL`, `LOGLEVEL`,
  `SOP_PROGRESS_FIFO`, `SOP_SHELL_MODE` (`run` or `precheck`),
  `SOP_SAVE_AS`, `SOP_APPEND_TO`, `SOP_PARSE`, `SOP_FILE_LINK`,
  `SOP_PARENT_DISPLAY`

Scripts report **their own** progress with `set_progress 10%` (not overall SOP
progress). The GUI gauge follows that FIFO.

### Downloading blocked assets (SOP 010)

Figma hotlinks (Google Fonts, Facebook CDNs, …) may be unreachable from
mainland China. SOP 010 instructs agents to fetch via HTTP proxy
`http://localhost:8118` (`http_proxy` / `https_proxy` or curl `--proxy`) and to
keep real assets under `web/assets/` — not placeholders.

## Repository layout

| Path | Role |
|------|------|
| `src/` | Engine, model, util, GUI (`gui/`), console (`ui/`) |
| `suite/` | SOP suites (`worldman/{default,zh_CN,ja}/`, …) |
| `extension/bash/` | PATH helpers for SOP scripts (`sop-script`) |
| `man/` | AsciiDoc man pages (+ locale scaffolds) |
| `po/` | gettext catalogs |
| `tests/` | Engine / project tests |
| `debian/`, `packaging/` | Distro metadata |

## Packaging / release notes

- Version comes from `debian/changelog` (pre-commit writes `VERSION`). Prefer
  `dch` for changelog bullets; do not edit solidified tagged stanzas.
- Release (`zfr lint` / `zfr publish`) only when explicitly requested.

## License

Copyright (C) 2026 Lenik <soptools@bodz.net>

Licensed under **AGPL-3.0-or-later**. See `LICENSE`.

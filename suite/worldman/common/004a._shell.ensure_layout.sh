#!/bin/bash
# parent: 001a
# Ensure the WorldMan monorepo layout (shared by Figma Make and Codex paths).
#
# Scoop contract: move remaining top-level app content into web/, keeping
# WorldMan root dirs (sop/docs/prisma/backend/web-e2e/mobile/…/docker/…).
#
# Figma Make: also archive export scaffolding, and retire .git by renaming it
# to <origin-basename>.git (gitignore *.git) so agents cannot reset to the
# raw export without destroying history.
# Codex: after a root-level front-end create, this scoops that app into web/
# and seeds sop/themes/; if the layout already exists, mainly re-seed themes
# and ensure git (no fabricated Figma archive).
# Run with cwd = project root (sopwin sets SOP_PROJECT_DIR and PATH).

. sop-script

set -euo pipefail

# Condition to exec (graph build uses this for initial exclude):
#   0 = ok to run; nonzero = don't run / exclude.
# Order: allow .figma; exclude if sop/ already present; exclude if not FE;
# otherwise allow (e.g. Codex root app to scoop into web/).
precheck() {
    if [ -d .figma ]; then
        sop_log 1 "Figma export detected (.figma/); allowing layout."
        return 0
    fi
    if [ -d sop ]; then
        sop_log 1 "sop/ already present; layout already complete — exclude."
        return 1
    fi
    if [ ! -f package.json ]; then
        sop_log 1 "No package.json at project root; not a front-end project — exclude."
        return 2
    fi
    sop_log 1 "Root package.json present; allowing layout scoop into web/."
    return 0
}

# Seed project sop/themes/ from the WorldMan suite attachment.
# Attachment lives at suite/worldman/themes/ (sibling of common/ + variants).
# The copy is a project fork (palettes + scripts/generate-theme-css.mjs) that
# may evolve with the product; 011 generates app CSS from it.
seed_sop_themes() {
    local src=""
    if [ -n "${SOP_DIR:-}" ]; then
        if [ -f "${SOP_DIR}/../themes/catalog.tsv" ] || [ -f "${SOP_DIR}/../themes/minor/web-palettes.mjs" ]; then
            src="${SOP_DIR}/../themes"
        elif [ -f "${SOP_DIR}/themes/catalog.tsv" ] || [ -f "${SOP_DIR}/themes/minor/web-palettes.mjs" ]; then
            src="${SOP_DIR}/themes"
        fi
    fi
    if [ -z "$src" ]; then
        sop_log 1 "Theme attachment not found beside SOP pack; skip sop/themes seed."
        return 0
    fi
    mkdir -p sop/themes
    cp -a "$src"/. sop/themes/
    sop_log 1 "Seeded project sop/themes/ fork (palettes + generate script) from suite attachment."
}

# Preserve lightweight Figma / agent scaffolding for inventory hints.
# The canonical Figma original lives outside this product tree for parallel
# reference; retiring .git (rename, not delete) prevents agents from resetting
# to the raw export while keeping the prior object store recoverable.
# Product tree should not keep these scaffolding paths at the root.
archive_figma_scaffolding() {
    local dest="sop/figma-archive"
    local moved=0
    mkdir -p "$dest"
    for path in .figma src/imports AGENT.md CLAUDE.md; do
        if [ -e "$path" ]; then
            mkdir -p "$dest/$(dirname "$path")"
            # Replace prior archive copy if re-run on a fresh export tree.
            rm -rf "$dest/$path"
            mv "$path" "$dest/$path"
            moved=1
            sop_log 1 "Archived $path → $dest/$path"
        fi
    done
    if [ "$moved" -eq 0 ]; then
        sop_log 2 "No Figma scaffolding (.figma / src/imports / AGENT.md / CLAUDE.md) to archive."
    else
        printf '%s\n' \
            '# Figma export archive' \
            '' \
            'Preserved by WorldMan step `004` (lightweight scaffolding only).' \
            'The canonical Figma original is kept outside this product tree for' \
            'parallel reference. Step `004` renames `.git` →' \
            '`<origin-basename>.git` (and gitignores `*.git`) so agents cannot' \
            'reset to the raw export, while the prior git dir stays on disk.' \
            'Use this archive plus the external original when writing' \
            '`sop/design-inventory.md` (010) or recovering demo/mock hints for' \
            'seed (040).' \
            '' \
            "Archived at: $(date -u +%Y-%m-%dT%H:%M:%SZ)" \
            >"$dest/README.md"
    fi
}

# Basename of origin remote URL (strip .git); fall back to cwd name.
origin_repo_basename() {
    local url base
    url=$(git remote get-url origin 2>/dev/null || true)
    if [ -n "$url" ]; then
        base=$(basename "${url}")
        base=${base%.git}
        base=${base%.GIT}
    fi
    if [ -z "${base:-}" ]; then
        base=$(basename "$(pwd)")
    fi
    # Keep a filesystem-safe token.
    base=$(printf '%s' "$base" | tr -c 'A-Za-z0-9._-' '_')
    if [ -z "$base" ] || [ "$base" = "." ] || [ "$base" = ".." ]; then
        base=origin
    fi
    printf '%s\n' "$base"
}

# Rename .git → <origin-basename>.git instead of deleting (dangerous).
# Leaves the object store recoverable; product history starts via git init.
retire_prior_git() {
    if [ ! -d .git ]; then
        sop_log 2 "No .git directory to retire."
        return 0
    fi
    local base dest
    base=$(origin_repo_basename)
    dest="${base}.git"
    if [ -e "$dest" ]; then
        dest="${base}.$(date -u +%Y%m%dT%H%M%SZ).git"
    fi
    mv .git "$dest"
    sop_log 1 "Retired prior git dir → ${dest} (not deleted)."
}

# Ensure root .gitignore ignores retired *.git directories.
ensure_gitignore_star_git() {
    local gi=.gitignore
    if [ -f "$gi" ] && grep -Eq '^[[:space:]]*\*\.git[[:space:]]*$' "$gi"; then
        return 0
    fi
    if [ -f "$gi" ] && [ -s "$gi" ]; then
        local last
        last=$(tail -c 1 "$gi" 2>/dev/null || true)
        if [ -n "$last" ] && [ "$last" != $'\n' ]; then
            printf '\n' >>"$gi"
        fi
    fi
    printf '%s\n' '*.git' >>"$gi"
    sop_log 1 "Added *.git to .gitignore (retired origin git dirs stay untracked)."
}

ensure_git_init_commit() {
    local msg="$1"
    if [ ! -d .git ]; then
        git init
        sop_log 1 "Initialized git repository."
    fi
    git add -A
    if git diff --cached --quiet; then
        sop_log 1 "Nothing to commit; skip [sop004]."
        return 0
    fi
    git commit -m "$msg"
    sop_log 1 "[sop004] commit recorded."
}

main() {
    set_progress 5%

    # Skip if a prior run already produced the WorldMan layout. Re-running would
    # move backend/prisma/sop/… into web/ and destroy the tree.
    if [ -d web ] && [ -d backend ] && [ -d prisma ] && [ -d sop ] && [ -d docs ] && {
           [ -f web/package.json ] || [ -d web/src ] ||
               [ -f web/vite.config.ts ] || [ -f web/vite.config.js ] ||
               [ -f web/vite.config.mts ] || [ -f web/index.html ]
       }; then
        seed_sop_themes
        set_progress 80%
        ensure_git_init_commit "$(cat <<'EOF'
[sop004] ensure layout and themes

- WorldMan layout already present; re-seeded sop/themes/ if needed
- Ensure git history exists for later [sopNNN] commits
EOF
)"
        set_progress 100%
        sop_log 1 "WorldMan layout already present under web/; skipping Figma refactor."
        return 0
    fi

    mkdir -p sop docs prisma backend web-e2e mobile mobile-e2e docker i-local i-medium
    set_progress 10%

    archive_figma_scaffolding
    set_progress 15%

    # Retire prior .git by rename (never rm -rf). Product history starts at the
    # WorldMan layout commit via git init below; agents cannot reset to the raw
    # export through the active repo. The Figma original may also live outside
    # this tree for parallel reference. Scaffolding under sop/figma-archive/ is
    # only lightweight export metadata.
    retire_prior_git
    set_progress 20%

    mkdir -p web
    set_progress 25%

    # Move remaining top-level export content into web/. Keep WorldMan root dirs
    # (sop/ already holds figma-archive/) and retired *.git dirs at the root.
    shopt -s dotglob nullglob
    keep_at_root='|web|sop|docs|prisma|backend|web-e2e|mobile|mobile-e2e|docker|i-local|i-medium|'
    for entry in * .[!.]* ..?*; do
        [ -e "$entry" ] || continue
        case "$entry" in
            *.git) continue ;;
        esac
        case "$keep_at_root" in
            *"|$entry|"*) continue ;;
        esac
        mv "$entry" "web/"
    done
    set_progress 45%

    # Keep a root .gitignore if the export had one under web/.
    [ -f web/.gitignore ] && mv web/.gitignore .
    ensure_gitignore_star_git
    set_progress 55%

    # sop/themes/ is a fork of the suite theme attachment (palettes + generate
    # script) for step 011 theming.
    seed_sop_themes
    set_progress 70%

    ensure_git_init_commit "$(cat <<'EOF'
[sop004] init from Figma export layout

- Move exported UI under web/; create standard WorldMan package dirs
- Archive Figma scaffolding under sop/figma-archive/ for inventory/seed recovery
- Retire prior .git as <origin-basename>.git; ignore *.git
- Seed sop/themes/ fork for later theming
EOF
)"
    set_progress 100%

    # Expected layout after this step:
    #   project/{sop,prisma,backend,web,web-e2e,mobile,mobile-e2e,docs,docker,i-local,i-medium,...}
    # The Figma-exported application must live only under web/.
    # Do not move repository-level files back into web/ after this point.

    sop_log 1 "Figma export refactored under web/; WorldMan layout ready."
}

sop_shell_entry "$@"

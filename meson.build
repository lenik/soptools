project(
    'soptools',
    'cpp',
    version: run_command(
        'sh',
        '-c', '''
        v=$(
            command -v zfr >/dev/null 2>&1 && zfr version 2>/dev/null || true
        )
        if [ -z "$v" ] && [ -f VERSION ]; then
            v=$(head -n1 VERSION | tr -d '\r')
            v=${v#v}
        fi
        if [ -z "$v" ]; then
            v="0.0.0" # FIXED TO 0.0.0, DO NOT MODIFY
        fi
        printf '%s' "$v"
        ''',
        check: false,
    ).stdout().strip(),
    license: 'AGPL-3.0-or-later',
    default_options: [
        'cpp_std=c++17',
        'warning_level=2',
    ],
)

project_author = 'Lenik (谢继雷)'
project_email = 'soptools@bodz.net'
project_year = 2026

asciidoctor = find_program('asciidoctor', required: true)
fs = import('fs')

prefix = get_option('prefix')
bindir = prefix / get_option('bindir')
datadir = prefix / get_option('datadir')
mandir = prefix / get_option('mandir')
localedir = prefix / get_option('localedir')
pkgdocdir = datadir / 'doc' / meson.project_name()

source_root = meson.project_source_root()
sop_builtin_dir = source_root / 'suite' / 'worldman' / 'default'
sop_pkgdatadir = datadir / meson.project_name()

config_h = configuration_data()
config_h.set_quoted('PROJECT_VERSION', meson.project_version())
config_h.set_quoted('PROJECT_AUTHOR', project_author)
config_h.set_quoted('PROJECT_EMAIL', project_email)
config_h.set('PROJECT_YEAR', project_year)
config_h.set_quoted('SOURCE_ROOT', source_root)
config_h.set_quoted('SOP_BUILTIN_DIR', sop_builtin_dir)
config_h.set_quoted('SOP_PKGDATADIR', get_option('prefix') / sop_pkgdatadir)
config_h.set_quoted('LOCALEDIR', localedir)

rsvg_convert = find_program('rsvg-convert', required: true)
suite_icon_svgs = {
    'worldman': 'assets' / 'icons' / 'suite' / 'worldman.svg',
    'wm': 'assets' / 'icons' / 'suite' / 'wm.svg',
    'vrischika': 'assets' / 'icons' / 'suite' / 'vrischika.svg',
}
suite_icon_pngs = []
foreach name, svg : suite_icon_svgs
    suite_icon_pngs += custom_target(
        'suite-icon-' + name,
        input: svg,
        output: name + '.png',
        command: [rsvg_convert, '-w', '32', '-h', '32', '@INPUT@', '-o', '@OUTPUT@'],
        build_by_default: true,
        install: true,
        install_dir: sop_pkgdatadir / 'icons' / 'suite',
    )
endforeach
# Uninstalled runs find PNGs next to the builddir outputs of the targets above.
config_h.set_quoted('SOP_BUILD_ICONDIR', meson.current_build_dir())

configure_file(
    output: 'config.h',
    configuration: config_h,
)
# bas_static (default true): prefer bas-*-static pkg-config modules so bas-c /
# bas-cpp / bas-ui (and similar) are linked from .a archives rather than .so.
if get_option('bas_static')
    bas_cpp_dep = dependency('bas-cpp-static', required: true)
else
    bas_cpp_dep = dependency('bas-cpp', required: true)
endif
bas_args = ['-DLOGGER_NAME=' + meson.project_name(), '-DTEXT_DOMAIN=' + meson.project_name()]
cpp_args_bas = bas_args



inc = include_directories('src', '.')

wx_config = find_program('wx-config', required: true)
wx_cflags = wx_config.full_path() != '' ? run_command(wx_config, '--cxxflags', check: true).stdout().strip().split() : []
wx_libs = wx_config.full_path() != '' ? run_command(wx_config, '--libs', 'std', check: true).stdout().strip().split() : []
wxwidgets = declare_dependency(
    compile_args: wx_cflags,
    link_args: wx_libs,
)
x11_dep = dependency('x11', required: true)
gio_dep = dependency('gio-2.0', required: true)

app_sources = [
    'src/sopwin.cpp',
    'src/util/paths.cpp',
    'src/util/suite_meta.cpp',
    'src/model/model.cpp',
    'src/model/model_parse.cpp',
    'src/model/suite_schema.cpp',
    'src/model/step_interact.cpp',
    'src/engine/engine.cpp',
    'src/engine/shell.cpp',
    'src/engine/apply.cpp',
    'src/engine/ai_output.cpp',
    'src/engine/gpt_response.cpp',
    'src/engine/project.cpp',
    'src/engine/stage_files.cpp',
    'src/engine/stage_watcher.cpp',
    'src/engine/agents.cpp',
    'src/engine/batch_incoming.cpp',
    'src/ui/console.cpp',
    'src/gui/app.cpp',
    'src/gui/display_util.cpp',
    'src/gui/theme.cpp',
    'src/gui/notify.cpp',
    'src/gui/x_clipboard.cpp',
    'src/gui/global_hotkeys.cpp',
    'src/gui/suite_status_bar.cpp',
    'src/gui/main_frame.cpp',
    'src/gui/main_frame_actions.cpp',
    'src/gui/main_frame_panes.cpp',
    'src/gui/help_dialogs.cpp',
    'src/graph/graph_node.cpp',
    'src/graph/graph_router.cpp',
    'src/graph/graph_model.cpp',
    'src/gui/graph_canvas.cpp',
    'src/gui/graph_canvas_layout.cpp',
    'src/gui/graph_canvas_paint.cpp',
    'src/gui/graph_style.cpp',
    'src/gui/log_view.cpp',
    'src/gui/paste_response_dialog.cpp',
    'src/gui/codex_copy_dialog.cpp',
    'src/gui/render_response_dialog.cpp',
    'src/gui/edit_frame.cpp',
]

executable(
    'sopwin',
    app_sources,
    include_directories: inc,
    dependencies: [bas_cpp_dep, wxwidgets, x11_dep, gio_dep],
    cpp_args: cpp_args_bas,
    install: true,
    install_dir: bindir,
    link_depends: suite_icon_pngs,
)

install_data(
    [
        'assets/icons/suite/worldman.svg',
        'assets/icons/suite/wm.svg',
        'assets/icons/suite/vrischika.svg',
    ],
    install_dir: sop_pkgdatadir / 'icons' / 'suite',
)

install_subdir(
    'suite',
    install_dir: datadir / meson.project_name(),
    strip_directory: false,
)
install_subdir(
    'extension',
    install_dir: datadir / meson.project_name(),
    strip_directory: false,
)

bash_files = [
    'sopwin.bash',
]

foreach file : bash_files
    name = fs.stem(file)
    install_data(
        file,
        install_dir: datadir / 'bash-completion' / 'completions',
        rename: name,
    )
endforeach

install_data(
    [
        'LICENSE',
        'README.md',
        'README-zh_CN.md',
    ],
    install_dir: pkgdocdir,
)

subdir('po')
subdir('tests')

man_puffs = [
    'soptools',
    'sopwin',
]
foreach puff : man_puffs
  custom_target(
    puff + '-man',
    input: 'man' / (puff + '.adoc'),
    output: puff + '.1',
    command: [
      asciidoctor,
      '-b', 'manpage',
      '-a', 'project-version=' + meson.project_version(),
      '-a', 'project-year=@0@'.format(project_year),
      '-a', 'project-author=' + project_author,
      '-a', 'project-email=' + project_email,
      '-o', '@OUTPUT@',
      '@INPUT@',
    ],
    build_by_default: true,
    install: true,
    install_dir: mandir / 'man1',
  )
endforeach

man_locales = ['ar', 'de', 'es_MX', 'fr', 'it', 'ja', 'ko', 'zh_CN']
man_names = ['soptools', 'sopwin']
foreach locale : man_locales
  foreach man_name : man_names
    man_src = 'man' / locale / (man_name + '.adoc')
    if fs.exists(man_src)
      custom_target(
        man_name + '-man-' + locale,
        input: man_src,
        output: locale + '-' + man_name + '.1',
        command: [
          asciidoctor,
          '-b', 'manpage',
          '-a', 'project-version=' + meson.project_version(),
          '-a', 'project-year=@0@'.format(project_year),
          '-a', 'project-author=' + project_author,
          '-a', 'project-email=' + project_email,
          '-o', '@OUTPUT@',
          '@INPUT@',
        ],
        build_by_default: true,
        install: false,
      )
    endif
  endforeach
endforeach

meson.add_install_script(
  'sh', '-euc', '''
    build="@0@"
    prefix="${MESON_INSTALL_DESTDIR_PREFIX:-${DESTDIR:-}${MESON_INSTALL_PREFIX:-}}"
    for loc in @1@; do
      for name in soptools sopwin; do
        src="$build/${loc}-${name}.1"
        [ -f "$src" ] || continue
        dest_dir="$prefix/share/man/${loc}/man1"
        mkdir -p "$dest_dir"
        # Packaged name matches Meson custom_target output (zfr lint ZL047).
        install -m644 "$src" "$dest_dir/${loc}-${name}.1"
        # man(1) looks up man/<locale>/man1/<name>.1
        ln -sfn "${loc}-${name}.1" "$dest_dir/${name}.1"
      done
    done
  '''.format(meson.current_build_dir(), ' '.join(man_locales)),
)

run_target(
    'look',
    command: [
        'bash',
        '-euc', '''
            tmpdir=$(mktemp -d)
            DESTDIR=$tmpdir meson install -C "@BUILD_ROOT@"
            tree "$tmpdir"
            rm -fr "$tmpdir"
        ''',
    ],
)

# Fast local debugging against the active installation prefix:
# symlink installed paths to project / build outputs (no packaging required).
# Note: Meson rewrites '\' to '/' in run_target commands — avoid backslashes.
run_target(
    'install-symlinks',
    command: [
        'bash',
        '-euc', '''
            prefix="@0@"
            bindir="@1@"
            datadir="@2@"
            mandir="@3@"
            pkgdata="$datadir/@4@"
            src="@5@"
            build="@6@"
            locales="@7@"

            # $1 = path to create/replace; remaining args = command.
            # Decide sudo from the path, not from argv0 (e.g. "rm").
            as_root() {
                local path="$1"
                shift
                local parent
                parent=$(dirname "$path")
                if [ -w "$parent" ] && { [ ! -e "$path" ] || [ -w "$path" ] || [ -L "$path" ]; }; then
                    "$@"
                else
                    sudo "$@"
                fi
            }

            symlink_force() {
                local target="$1" linkpath="$2"
                if [ -L "$linkpath" ]; then
                    as_root "$linkpath" rm -f "$linkpath"
                elif [ -e "$linkpath" ]; then
                    echo "Replacing non-symlink path with symlink: $linkpath"
                    as_root "$linkpath" rm -rf "$linkpath"
                fi
                as_root "$linkpath" mkdir -p "$(dirname "$linkpath")"
                as_root "$linkpath" ln -sfn "$target" "$linkpath"
                echo "Linked $linkpath -> $target"
            }

            as_root "$pkgdata" mkdir -p "$bindir" "$datadir/bash-completion/completions" "$mandir/man1" "$pkgdata"

            symlink_force "$build/sopwin" "$bindir/sopwin"
            symlink_force "$build/sopwin.1" "$mandir/man1/sopwin.1"
            symlink_force "$build/soptools.1" "$mandir/man1/soptools.1"
            symlink_force "$src/sopwin.bash" "$datadir/bash-completion/completions/sopwin"

            for sop in suite extension; do
                symlink_force "$src/$sop" "$pkgdata/$sop"
            done

            for loc in $locales; do
                for name in soptools sopwin; do
                    built="$build/${loc}-${name}.1"
                    [ -f "$built" ] || continue
                    symlink_force "$built" "$mandir/$loc/man1/${name}.1"
                done
            done

            echo "Symlinks installed under $prefix"
        '''.format(
            get_option('prefix'),
            bindir,
            datadir,
            mandir,
            meson.project_name(),
            meson.project_source_root(),
            meson.project_build_root(),
            ' '.join(man_locales),
        ),
    ],
)

run_target(
    'uninstall-symlinks',
    command: [
        'bash',
        '-euc', '''
            bindir="@0@"
            datadir="@1@"
            mandir="@2@"
            pkgdata="$datadir/@3@"
            locales="@4@"

            remove_symlink() {
                local p="$1"
                if [ -L "$p" ]; then
                    if [ -w "$(dirname "$p")" ]; then
                        rm -f "$p"
                    else
                        sudo rm -f "$p"
                    fi
                    echo "Removed $p"
                elif [ -e "$p" ]; then
                    echo "Skipped (not a symlink): $p"
                fi
            }

            remove_symlink "$bindir/sopwin"
            remove_symlink "$mandir/man1/sopwin.1"
            remove_symlink "$mandir/man1/soptools.1"
            remove_symlink "$datadir/bash-completion/completions/sopwin"
            remove_symlink "$pkgdata/suite"
            remove_symlink "$pkgdata/extension"

            for loc in $locales; do
                for name in soptools sopwin; do
                    remove_symlink "$mandir/$loc/man1/${name}.1"
                done
            done
        '''.format(
            bindir,
            datadir,
            mandir,
            meson.project_name(),
            ' '.join(man_locales),
        ),
    ],
)

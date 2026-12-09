/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#define _POSIX_C_SOURCE 200809L

#include "config.h"
#include "ui/console.hpp"
#include "gui/gui.hpp"
#include "util/paths.hpp"
#include "engine/engine.hpp"
#include "model/suite_schema.hpp"

#include <cstdlib>
#include <cstring>
#include <getopt.h>
#include <stdio.h>
#include <string>
#include <utility>
#include <vector>
#include <unistd.h>
#include <bas/locale/i18n.h>
#include <bas/log/deflog.h>

extern "C" {
#include <bas/proc/env.h>
}

enum {
    OPT_VERSION = 256,
    OPT_SOP_DIR = 257,
    OPT_CONSOLE = 258,
    OPT_GUI = 259,
    OPT_CHDIR = 260,
    OPT_SUITE = 261,
    OPT_STAGE_DIR = 262,
};

enum class SopCmd {
    Open,
    Run,
    SopDlg,
    Edit,
    Version,
};

define_logger();

static int verbose;

static void usage(FILE *out) {
    fputs("Usage: sopwin [OPTIONS] [CMD=open] ARGS...\n"
          "Guide project construction through SOP workflow steps.\n\n"
          "Commands:\n"
          "  open [PROJECTDIR]   Show main window and open the project (default)\n"
          "  run PROJECTDIR      Run SOP in console mode\n"
          "  sopdlg             Pseudo-agent dialog (Save-As / Append-To / drop)\n"
          "  copydlg             Alias for sopdlg\n"
          "  edit SOPDIR         Show SOP editor\n"
          "  version             Print version and exit\n\n"
          "Global options:\n"
          "  -s, --suite NAME     SOP suite under suite/ (default: worldman)\n"
          "  -l, --variant NAME   suite variant (locale or e.g. simple; default: from LANG)\n"
          "  -o, --origin STEP    start / Home-reset at STEP (020, 20, 020a, …)\n"
          "  -S, --sop-dir DIR    SOP directory (overrides --suite / --variant)\n"
          "      --stage-dir DIR  watch DIR for incoming files (also SOP_STAGE_DIR)\n"
          "  -b, --batch          enable Batch mode on start (GUI)\n"
          "  -t, --title          enable Copy title only on start (GUI)\n"
          "  -i, --show-ignored   show Require-* ignored nodes (default: hidden)\n"
          "  -E, --hide-excluded  hide unchosen Select options (default: shown)\n"
          "  -D, --define NAME[=VALUE]\n"
          "                       set suite schema.json bit/enum (repeatable;\n"
          "                       overrides sop/status; bare NAME sets bit true)\n"
          "  -c, --console        alias for: run (deprecated)\n"
          "  -g, --gui            alias for: open (deprecated)\n"
          "  -C, --chdir DIR      project directory (exact path; default: cwd / .git)\n"
          "  -v, --verbose        repeat for more verbose loggings\n"
          "  -q, --quiet          show less logging messages\n"
          "  -h, --help           display this help and exit\n"
          "      --version        output version information and exit\n\n"
          "Suite variant (default / simple / zh_CN / ja, …) defaults from LANG /\n"
          "LC_ALL / LC_MESSAGES unless -l/--variant or --sop-dir is set.\n"
          "A locale name is just another variant (e.g. -lzh_CN).\n\n"
          "sopdlg options (after 'sopdlg' / 'copydlg'):\n"
          "  -t, --title TEXT     window title\n"
          "  -s, --status TEXT    status bar text\n"
          "      --paste          paste-response mode (chat)\n"
          "      --confirm        confirm-only mode (code)\n"
          "      --stage-dir DIR  stagedir for expected files\n"
          "      --expected FILE  expected project-relative path (repeatable)\n"
          "Env: SOP_SAVE_AS SOP_APPEND_TO SOP_PARSE SOP_FILE_LINK\n"
          "     SOP_PARENT_DISPLAY SOP_PROJECT_DIR PROMPT_FILE RESPONSE_FILE\n\n",
          out);
    fprintf(out, "Report bugs to: <%s>\n", PROJECT_EMAIL);
}

static void print_version() {
    printf("sopwin %s\n", PROJECT_VERSION);
    printf("Copyright (C) %d %s\n", PROJECT_YEAR, PROJECT_AUTHOR);
    fputs("License AGPL-3.0-or-later: <https://www.gnu.org/licenses/agpl-3.0.html>\n"
          "This is free software: you are free to change and redistribute it.\n"
          "This project opposes AI exploitation and AI hegemony.\n"
          "This project rejects mindless MIT-style licensing and politically naive "
          "BSD-style licensing.\n"
          "There is NO WARRANTY, to the extent permitted by law.\n",
          stdout);
}

static bool has_display() {
    const char *display = getenv("DISPLAY");
    return display && display[0] != '\0';
}

static bool is_cmd_token(const char *s) {
    return s && (!strcmp(s, "open") || !strcmp(s, "run") || !strcmp(s, "sopdlg") ||
                 !strcmp(s, "copydlg") || !strcmp(s, "edit") || !strcmp(s, "version"));
}

static SopCmd parse_cmd(const char *s) {
    if (!strcmp(s, "run")) {
        return SopCmd::Run;
    }
    if (!strcmp(s, "sopdlg") || !strcmp(s, "copydlg")) {
        return SopCmd::SopDlg;
    }
    if (!strcmp(s, "edit")) {
        return SopCmd::Edit;
    }
    if (!strcmp(s, "version")) {
        return SopCmd::Version;
    }
    return SopCmd::Open;
}

int main(int argc, char **argv) {
    const char *exe = self_exe();
    (void)exe;
    init_i18n(LOCALEDIR);
    std::string sop_dir;
    std::string suite = "worldman";
    std::string variant; /* empty → suite_variant_from_env() */
    std::string origin_ref;
    std::string chdir_dir;
    std::string project_arg;
    std::string stage_dir_cli;
    bool force_console = false;
    bool force_gui = false;
    bool batch_on_start = false;
    bool title_only_on_start = false;
    bool show_ignored = false;
    bool show_excluded = true;
    std::vector<std::pair<std::string, std::string>> config_defines;
    SopCmd cmd = SopCmd::Open;

    static const struct option long_opts[] = {
        {"suite", required_argument, NULL, 's'},
        {"variant", required_argument, NULL, 'l'},
        {"origin", required_argument, NULL, 'o'},
        {"sop-dir", required_argument, NULL, 'S'},
        {"sop", required_argument, NULL, 'S'}, /* deprecated alias */
        {"stage-dir", required_argument, NULL, OPT_STAGE_DIR},
        {"batch", no_argument, NULL, 'b'},
        {"title", no_argument, NULL, 't'},
        {"show-ignored", no_argument, NULL, 'i'},
        {"hide-excluded", no_argument, NULL, 'E'},
        {"define", required_argument, NULL, 'D'},
        {"console", no_argument, NULL, 'c'},
        {"gui", no_argument, NULL, 'g'},
        {"chdir", required_argument, NULL, 'C'},
        {"verbose", no_argument, NULL, 'v'},
        {"quiet", no_argument, NULL, 'q'},
        {"help", no_argument, NULL, 'h'},
        {"version", no_argument, NULL, OPT_VERSION},
        {NULL, 0, NULL, 0},
    };

    /* Parse only global options; stop before CMD / non-option args. */
    optind = 1;
    for (;;) {
        if (optind < argc && argv[optind] && argv[optind][0] != '-') {
            break;
        }
        int c = getopt_long(argc, argv, "+s:l:o:S:btiED:cgC:vqh", long_opts, NULL);
        if (c == -1) {
            break;
        }
        switch (c) {
        case 's':
            suite = optarg;
            break;
        case 'l':
            variant = optarg;
            break;
        case 'o':
            origin_ref = optarg;
            break;
        case 'S':
            sop_dir = optarg;
            break;
        case 'b':
            batch_on_start = true;
            break;
        case 't':
            title_only_on_start = true;
            break;
        case 'i':
            show_ignored = true;
            break;
        case 'E':
            show_excluded = false;
            break;
        case 'D': {
            std::string arg = optarg ? optarg : "";
            if (arg.empty()) {
                fputs("sopwin: -D/--define requires NAME or NAME=VALUE\n", stderr);
                return 1;
            }
            const size_t eq = arg.find('=');
            std::string name;
            std::string value;
            if (eq == std::string::npos) {
                name = arg;
                value.clear(); /* bit → true */
            } else {
                name = arg.substr(0, eq);
                value = arg.substr(eq + 1);
            }
            if (name.empty()) {
                fputs("sopwin: -D/--define: empty NAME\n", stderr);
                return 1;
            }
            config_defines.emplace_back(std::move(name), std::move(value));
            break;
        }
        case 'c':
            force_console = true;
            cmd = SopCmd::Run;
            break;
        case 'g':
            force_gui = true;
            cmd = SopCmd::Open;
            break;
        case 'C':
            chdir_dir = optarg;
            break;
        case 'v':
            verbose++;
            break;
        case 'q':
            verbose = -1;
            break;
        case 'h':
            usage(stdout);
            return 0;
        case OPT_VERSION:
            print_version();
            return 0;
        case OPT_STAGE_DIR:
            stage_dir_cli = optarg;
            break;
        default:
            usage(stderr);
            return 1;
        }
    }

    argc -= optind;
    argv += optind;

    if (argc > 0 && is_cmd_token(argv[0])) {
        cmd = parse_cmd(argv[0]);
        argc--;
        argv++;
    }

    if (cmd == SopCmd::Version) {
        print_version();
        return 0;
    }

    if (cmd == SopCmd::SopDlg) {
        return run_sopdlg_mode(argc, argv);
    }

    if (cmd == SopCmd::Edit) {
        std::string edit_dir;
        if (argc > 0) {
            edit_dir = argv[0];
        } else if (!sop_dir.empty()) {
            edit_dir = sop_dir;
        } else {
            fputs("sopwin edit: SOPDIR required\n", stderr);
            return 1;
        }
        return run_edit_mode(edit_dir, argc, argv);
    }

#ifdef SOURCE_ROOT
    const std::string source_root = SOURCE_ROOT;
#else
    const std::string source_root = ".";
#endif

    SopRuntimeOptions opts;
    opts.verbose = verbose;
    opts.batch = batch_on_start;
    opts.copy_title_only = title_only_on_start;
    opts.show_ignored = show_ignored;
    opts.show_excluded = show_excluded;
    opts.config_defines = std::move(config_defines);
    opts.sop_dir = resolve_sop_dir(sop_dir, suite, variant, source_root);
    opts.origin_ref = origin_ref;

    if (!stage_dir_cli.empty()) {
        opts.stage_dir = stage_dir_cli;
    } else if (const char *env_stage = getenv("SOP_STAGE_DIR")) {
        if (env_stage[0]) {
            opts.stage_dir = env_stage;
        }
    }

    if (argc > 0) {
        project_arg = argv[0];
    }

    if (!chdir_dir.empty()) {
        /* -C is an explicit project root — do not walk up to a parent .git. */
        opts.project_dir = absolute_project_dir(chdir_dir);
    } else if (!project_arg.empty()) {
        opts.project_dir = absolute_project_dir(project_arg);
    } else {
        opts.project_dir = find_project_dir(".");
    }

    if (cmd == SopCmd::Run || force_console) {
        opts.console = true;
        opts.gui = false;
    } else if (force_gui || cmd == SopCmd::Open) {
        opts.console = false;
        opts.gui = has_display();
        if (!opts.gui) {
            opts.console = true;
        }
    } else {
        opts.gui = has_display();
        opts.console = !opts.gui;
    }

    if (cmd == SopCmd::Run && project_arg.empty() && chdir_dir.empty()) {
        fputs("sopwin run: PROJECTDIR required\n", stderr);
        return 1;
    }

    /* Validate -D before opening the GUI / loading the full SOP. */
    if (!opts.config_defines.empty()) {
        std::string schema_err;
        const SopSuiteSchema schema =
            load_suite_schema(suite_schema_path_for_sop_dir(opts.sop_dir), &schema_err);
        if (!schema_err.empty() && schema.empty()) {
            fprintf(stderr, "sopwin: suite schema: %s\n", schema_err.c_str());
            return 1;
        }
        std::string define_err;
        if (!validate_suite_config_defines(schema, opts.config_defines, &define_err)) {
            fprintf(stderr, "sopwin: %s\n", define_err.c_str());
            return 1;
        }
    }

    SopEngine engine(opts);

    if (opts.gui && cmd == SopCmd::Open) {
        return run_gui_mode(engine, argc, argv);
    }
    return run_console_mode(engine);
}

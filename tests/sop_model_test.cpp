/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "model/model.hpp"
#include "model/step_interact.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>

#ifndef TEST_SOP_DIR
#define TEST_SOP_DIR "../suite/worldman/default"
#endif

namespace fs = std::filesystem;

static int failures;

static void expect_true(const char *name, bool ok) {
    if (!ok) {
        fprintf(stderr, "FAIL %s\n", name);
        failures++;
    }
}

static void expect_eq_int(const char *name, int got, int want) {
    if (got != want) {
        fprintf(stderr, "FAIL %s: got %d want %d\n", name, got, want);
        failures++;
    }
}

static void expect_eq_str(const char *name, const std::string &got, const std::string &want) {
    if (got != want) {
        fprintf(stderr, "FAIL %s: got '%s' want '%s'\n", name, got.c_str(), want.c_str());
        failures++;
    }
}

int main(void) {
    const fs::path sop_dir = fs::path(TEST_SOP_DIR);
    if (!fs::is_directory(sop_dir)) {
        fprintf(stderr, "FAIL missing suite/worldman/default at %s\n", TEST_SOP_DIR);
        return 1;
    }

    expect_true("humanize create_prd", humanize_name("create_prd") == "Create Prd");

    auto step = parse_sop_file((sop_dir / ".." / "common" / "004a._shell.ensure_layout.sh").string());
    expect_true("parse shell step", step.has_value());
    if (step) {
        expect_eq_int("seq", step->seq, 4);
        expect_eq_str("step id", sop_step_id(*step), "004ashell");
        expect_true("variant a", step->variant == 'a');
        expect_true("role shell", step->role == SopRole::Shell);
        expect_true("has shell script", !step->shell_script.empty());
        expect_true("kind shell", step->kind == SopStepKind::Shell);
        expect_true("has shebang", step->shell_script.rfind("#!/bin/bash", 0) == 0);
        expect_true("sources sop-script", step->shell_script.find(". sop-script") != std::string::npos);
        expect_true("defines precheck", step->shell_script.find("precheck()") != std::string::npos);
        expect_true("defines main", step->shell_script.find("main()") != std::string::npos);
        expect_true("calls sop_shell_entry",
                    step->shell_script.find("sop_shell_entry") != std::string::npos);
        expect_true("action node", step->is_action());
        expect_true("not user", !step->is_user());
        expect_true("shell not prompt copy", step->is_automatable() && !step->is_prompt_copy());
        expect_true("shell not alt", !step->is_alt_branch());
        expect_true("004 parent 001a", step->parents.size() == 1 && step->parents[0] == "001a");
    }

    auto gpt = parse_sop_file((sop_dir / "020a.__chat.create_prd.get").string());
    expect_true("parse gpt step", gpt.has_value());
    if (gpt) {
        expect_eq_str("gpt id", sop_step_id(*gpt), "020achat");
        expect_true("kind ai", gpt->kind == SopStepKind::AiOutput);
        expect_true("gpt get", gpt->is_chat_get());
        expect_eq_str("save-as", gpt->save_as, "sop/PRD.md");
        expect_true("file-link inode", gpt->file_link == SopFileLink::Inode);
        expect_true("parse multi-parts", gpt->has_parse_format("multi-parts"));
        expect_eq_int("append-tos", static_cast<int>(gpt->append_tos.size()), 4);
        if (!gpt->append_tos.empty()) {
            expect_eq_str("append dest0", gpt->append_tos[0].dest, "sop/TUC.md");
            expect_eq_str("append pat0", gpt->append_tos[0].pattern, "TUC*.md");
            expect_true("append delete0", gpt->append_tos[0].delete_src);
        }
        expect_true("output path", !gpt->output_paths.empty());
        expect_true("user node", gpt->is_user());
        expect_true("not automatable", !gpt->is_automatable());
        expect_true("gpt prompt copy", gpt->is_prompt_copy());
        expect_true("gpt default", !gpt->is_alt_branch());
        expect_true("body starts with heading", gpt->body.rfind("# Create PRD", 0) == 0 ||
                                                    gpt->body.find("# Create PRD") != std::string::npos);
        expect_true("no vim modeline in body", gpt->body.find("vim:") == std::string::npos);
        expect_true("no emacs modeline in body", gpt->body.find("-*-") == std::string::npos);
    }

    auto schema = parse_sop_file((sop_dir / "030a.__chat.create_prisma_schema.get").string());
    expect_true("parse schema gpt", schema.has_value());
    if (schema) {
        expect_eq_str("030 save-as", schema->save_as, "prisma/schema.prisma");
        expect_true("030 file-link default", schema->file_link == SopFileLink::Default);
        expect_true("030 no parse", schema->parse_formats.empty());
        expect_true("030 interaction none", schema->interaction == SopInteraction::None);
    }

    auto seed = parse_sop_file((sop_dir / "040a.__chat.create_seed.get").string());
    expect_true("parse seed gpt", seed.has_value());
    if (seed) {
        expect_eq_str("040 save-as", seed->save_as, "prisma/seed.ts");
        expect_true("040 no parse", seed->parse_formats.empty());
    }

    auto prompt = parse_sop_file((sop_dir / "050a.__chat.write_backend_prompt.get").string());
    expect_true("parse backend prompt gpt", prompt.has_value());
    if (prompt) {
        expect_true("050 parse multi-parts", prompt->has_parse_format("multi-parts"));
        expect_true("050 interaction select", prompt->interaction == SopInteraction::Select);
    }

    auto wf = parse_sop_file((sop_dir / "100a.__chat.create_workflows.get").string());
    expect_true("parse workflows gpt", wf.has_value());
    if (wf) {
        expect_eq_str("100 save-as", wf->save_as, "web-e2e/workflows.md");
        expect_true("100 no parse", wf->parse_formats.empty());
        expect_true("100 interaction none", wf->interaction == SopInteraction::None);
    }

    auto prep = parse_sop_file((sop_dir / "050z.__code.prepare_backend_implementation.md").string());
    expect_true("parse 050z prepare", prep.has_value());
    if (prep) {
        expect_eq_str("050z id", sop_step_id(*prep), "050zcode");
        expect_true("050z alt", prep->is_alt_branch());
    }

    auto theme = parse_sop_file((sop_dir / "011a.__code.theme_web.md").string());
    expect_true("parse theme step", theme.has_value());
    if (theme) {
        expect_eq_str("theme id", sop_step_id(*theme), "011acode");
        expect_true("theme extend previous", theme->extend == SopExtend::Previous);
        expect_true("theme body has heading", theme->body.find("#") != std::string::npos);
    }

    auto codex = parse_sop_file((sop_dir / "010a.__code.refactor_web.md").string());
    expect_true("parse codex step", codex.has_value());
    if (codex) {
        expect_eq_str("codex id", sop_step_id(*codex), "010acode");
        expect_true("codex user", codex->is_user());
        expect_true("codex not automatable", !codex->is_automatable());
        expect_true("codex prompt copy", codex->is_prompt_copy());
        expect_true("codex no extend", codex->extend == SopExtend::None);
        /* Prompt contains ```bash examples — must stay AiOutput, not Shell. */
        expect_true("010a kind ai (not shell from bash fence)",
                    codex->kind == SopStepKind::AiOutput);
        expect_true("010a no shell_script from fence", codex->shell_script.empty());
    }

    auto alt = parse_sop_file((sop_dir / "020z.__code.create_prd.md").string());
    expect_true("parse z alt step", alt.has_value());
    if (alt) {
        expect_eq_str("alt id", sop_step_id(*alt), "020zcode");
        expect_true("alt variant z", alt->variant == 'z');
        expect_true("alt role codex", alt->role == SopRole::Code);
        expect_true("alt is alt branch", alt->is_alt_branch());
        expect_true("alt prompt copy", alt->is_prompt_copy());
    }

    auto figm = parse_sop_file((sop_dir / "001a.__figm.create_web.get").string());
    expect_true("parse figm 001a", figm.has_value());
    if (figm) {
        expect_eq_str("figm id", sop_step_id(*figm), "001afigm");
        expect_true("figm role", figm->role == SopRole::Figm);
        expect_true("figm get", figm->is_figm_get());
        expect_true("figm paste get", figm->is_paste_get());
        expect_true("figm has input", step_has_input_variables(*figm));
        auto inputs = parse_inputs(figm->body);
        expect_eq_int("figm input count", static_cast<int>(inputs.size()), 1);
        if (!inputs.empty()) {
            expect_eq_str("figm input title", inputs[0].title, "Web creation prompt");
        }
    }

    auto create_web = parse_sop_file((sop_dir / "007z.__code.create_web.md").string());
    expect_true("parse 007z create_web", create_web.has_value());
    if (create_web) {
        expect_eq_str("007z id", sop_step_id(*create_web), "007zcode");
        expect_true("007z alt", create_web->is_alt_branch());
        expect_true("007z parent 004a",
                    create_web->parents.size() == 1 && create_web->parents[0] == "004a");
        expect_true("007z mentions web/", create_web->body.find("`web/`") != std::string::npos ||
                                              create_web->body.find("web/") != std::string::npos ||
                                              create_web->body.find("webdesign") != std::string::npos);
        expect_true("007z Tailwind or PRD",
                    create_web->body.find("Tailwind") != std::string::npos ||
                        create_web->body.find("PRD") != std::string::npos);
    }

    {
        const std::string sample =
            "Lead\n<input title=\"Web creation prompt\">\ndefault ask\n</input>\nTail\n";
        auto inputs = parse_inputs(sample);
        expect_eq_int("parse_inputs count", static_cast<int>(inputs.size()), 1);
        std::string applied =
            apply_step_interactions(sample, {}, {}, {}, {}, inputs, {"build a ballet app"}, "");
        expect_true("input replaced", applied.find("build a ballet app") != std::string::npos);
        expect_true("input tag gone", applied.find("<input") == std::string::npos);
        expect_true("lead kept", applied.rfind("Lead", 0) == 0);
    }

    SopDefinition def = load_sop_directory(sop_dir.string());
    expect_true("load sop dir", !def.steps.empty());
    expect_true("common 004a loaded into variant", def.steps.count("004ashell") == 1);
    if (def.steps.count("004ashell")) {
        expect_true("004 filepath under common/",
                    def.steps.at("004ashell").filepath.find("/common/") != std::string::npos);
    }
    {
        const SopExprContext ctx = make_expr_context(sop_dir.string(), "/tmp/proj");
        expect_true("suitedir is suite root",
                    !ctx.suitedir.empty() &&
                        fs::path(ctx.suitedir).filename() == "worldman");
        const std::string expanded =
            expand_step_exprs("see ${suitedir}/webdesign and ${unknown} keep --${name}", ctx);
        expect_true("suitedir expanded",
                    expanded.find(ctx.suitedir + "/webdesign") != std::string::npos);
        expect_true("unknown kept literal", expanded.find("${unknown}") != std::string::npos);
        expect_true("css ${name} kept", expanded.find("--${name}") != std::string::npos);
        expect_true("no raw suitedir token left",
                    expanded.find("${suitedir}") == std::string::npos);
    }
    expect_true("011 absorbed into 010", def.steps.count("011acode") == 0);
    expect_true("010 remains", def.steps.count("010acode") == 1);
    if (def.steps.count("010acode")) {
        const SopStep &s010 = def.steps.at("010acode");
        const std::string &body = s010.body;
        expect_true("010 body has refactor", body.find("Refactor") != std::string::npos ||
                                                 body.find("refactor") != std::string::npos);
        expect_true("010 body has theme extend", body.find("Theme") != std::string::npos ||
                                                     body.find("vibe-themes") != std::string::npos ||
                                                     body.find("styleclass") != std::string::npos);
        /* Frontmatter is stripped before merge; body prose may still mention the key. */
        expect_true("no yaml frontmatter fence in merged body",
                    body.rfind("---", 0) != 0 && body.find("\n---\n") == std::string::npos);
        expect_true("010 single parent after hub synth", s010.parents.size() == 1);
        expect_true("010 parent is hub", !s010.parents.empty() && s010.parents[0].rfind("hub", 0) == 0);
    }
    if (def.steps.count("010zcode")) {
        const SopStep &s010z = def.steps.at("010zcode");
        expect_true("010z reuses same hub",
                    !s010z.parents.empty() && def.steps.at("010acode").parents == s010z.parents);
    }
    expect_true("join hub synthesized", !def.join_hubs.empty());
    if (!def.join_hubs.empty()) {
        expect_eq_int("hub parent count", static_cast<int>(def.join_hubs[0].parents.size()), 2);
        expect_true("hub has 004a",
                    std::find(def.join_hubs[0].parents.begin(), def.join_hubs[0].parents.end(),
                              "004a") != def.join_hubs[0].parents.end());
        expect_true("hub has 007z",
                    std::find(def.join_hubs[0].parents.begin(), def.join_hubs[0].parents.end(),
                              "007z") != def.join_hubs[0].parents.end());
    }
    expect_true("short id helper", sop_short_id(4, 'a') == "004a");
    expect_eq_str("find by short", find_step_id_by_short(def, "004a"), "004ashell");
    expect_eq_str("origin 20", resolve_origin_ref(def, "20"), "020achat");
    expect_eq_str("origin 020", resolve_origin_ref(def, "020"), "020achat");
    expect_eq_str("origin 020z", resolve_origin_ref(def, "020z"), "020zcode");
    expect_true("origin unknown empty", resolve_origin_ref(def, "999").empty());
    expect_true("no seq 11 after merge",
                std::find(def.seq_order.begin(), def.seq_order.end(), 11) == def.seq_order.end());
    expect_true("branch at 020", def.branch_groups[20].step_ids.size() >= 2);
    if (def.branch_groups[20].step_ids.size() >= 2) {
        expect_eq_str("020 default first", def.branch_groups[20].step_ids.front(), "020achat");
    }

    auto order = build_active_step_order(def, {});
    expect_true("active order", !order.empty());

    return failures == 0 ? 0 : 1;
}

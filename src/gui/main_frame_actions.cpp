/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/main_frame.hpp"
#include "gui/theme.hpp"
#include "gui/notify.hpp"
#include "gui/display_util.hpp"
#include "gui/help_dialogs.hpp"
#include "gui/paste_response_dialog.hpp"
#include "gui/render_response_dialog.hpp"
#include "gui/codex_copy_dialog.hpp"
#include "engine/project.hpp"
#include "engine/stage_files.hpp"
#include "engine/agents.hpp"
#include "engine/batch_incoming.hpp"
#include "engine/gpt_response.hpp"
#include "model/step_interact.hpp"

#include <wx/wx.h>
#include <wx/filedlg.h>
#include <wx/textdlg.h>
#include <wx/scrolwin.h>
#include <wx/statline.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/radiobox.h>
#include <wx/choicdlg.h>

#include "config.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include <fstream>
#include <sstream>
#include <functional>
#include <string>
#include <thread>
#include <algorithm>

#include "gui/command_ids.hpp"

namespace {

/* Copy title only: trailing newline so paste lands the caret on the next line. */
std::string clipboard_text_for_step(bool title_only, const std::string &title,
                                    const std::string &body) {
    if (!title_only) {
        return body;
    }
    std::string out = title;
    if (out.empty() || out.back() != '\n') {
        out.push_back('\n');
    }
    return out;
}

}  // namespace

wxRect MainFrame::ContentAreaRect() const {
    int cw = 0;
    int ch = 0;
    GetClientSize(&cw, &ch);

    int top = 0;
    int bottom = ch;

    if (toolbar_ && toolbar_->IsShown()) {
        /* Prefer height over GetBottom() — the latter can drift after pane
         * show/hide cycles and leave a growing gap above the graph. */
        top = std::max(0, toolbar_->GetSize().GetHeight());
    }

    if (wxStatusBar *sb = GetStatusBar()) {
        if (sb->IsShown()) {
            const int sb_h = std::max(sb->GetSize().GetHeight(), sb->GetBestSize().GetHeight());
            int cand = ch - sb_h;
            const int sb_y = sb->GetPosition().y;
            if (sb_y > top && sb_y <= ch) {
                cand = std::min(cand, sb_y);
            }
            bottom = std::min(bottom, cand);
        }
    }

    if (bottom < top) {
        bottom = top;
    }
    return wxRect(0, top, std::max(0, cw), bottom - top);
}

void MainFrame::RelayoutMainPanes() {
    if (!content_panel_) {
        return;
    }
    const wxRect area = ContentAreaRect();
    if (area.GetWidth() <= 0 || area.GetHeight() <= 0) {
        return;
    }
    if (content_panel_->GetRect() != area) {
        content_panel_->SetSize(area);
    }
    /* Keep chrome above content. */
    if (toolbar_) {
        toolbar_->Raise();
    }
    if (wxStatusBar *sb = GetStatusBar()) {
        sb->Raise();
    }
    content_panel_->Layout();
    if (graph_pane_) {
        graph_pane_->Layout();
    }
    if (main_pane_) {
        main_pane_->Layout();
    }
    if (detail_pane_) {
        detail_pane_->Layout();
    }
    if (work_splitter_) {
        work_splitter_->Layout();
        work_splitter_->UpdateSize();
    }
    if (splitter_) {
        splitter_->Layout();
        splitter_->UpdateSize();
        if (splitter_->IsSplit()) {
            const int client_h = splitter_->GetClientSize().y;
            const int min_pane = splitter_->GetMinimumPaneSize();
            const int max_sash = std::max(min_pane, client_h - min_pane - 4);
            /* Default 1:1 graph|content until the user drags the sash. */
            if (graph_split_sash_ <= 0 && client_h > min_pane * 2) {
                graph_split_sash_ = client_h / 2;
            }
            /* Sash stays at the remembered value (gravity 0). Only clamp when illegal. */
            int sash = graph_split_sash_ > 0 ? graph_split_sash_ : splitter_->GetSashPosition();
            sash = std::clamp(sash, min_pane, max_sash);
            if (sash != splitter_->GetSashPosition()) {
                ignore_graph_sash_event_ = true;
                splitter_->SetSashPosition(sash);
                ignore_graph_sash_event_ = false;
            }
        }
    }
    if (graph_ && graph_->IsShown()) {
        graph_->SendSizeEvent();
    }
}

void MainFrame::OnFrameSize(wxSizeEvent &evt) {
    evt.Skip();
    RelayoutMainPanes();
    if (toolbar_) {
        toolbar_->Refresh(true);
    }
    if (wxStatusBar *sb = GetStatusBar()) {
        sb->Refresh(true);
    }
}

void MainFrame::append_log(int level, const std::string &msg) {
    /* Levels: 0=error, 1=info (user actions), 2+=debug. Log pane keeps all;
     * -v/-vv also mirror to stderr when verbose >= level. */
    if (log_view_) {
        log_view_->Append(level, msg);
    }
    const int verbose = engine_ ? engine_->options().verbose : 0;
    if (verbose >= level) {
        std::fprintf(stderr, "sopwin[%d]: %s\n", level, msg.c_str());
    }
}

SuiteStatusBar *MainFrame::SuiteBar() {
    return dynamic_cast<SuiteStatusBar *>(GetStatusBar());
}

void MainFrame::RefreshSuiteBadge() {
    if (SuiteStatusBar *sb = SuiteBar()) {
        sb->SetSuiteMeta(load_suite_meta(engine_->options().sop_dir));
    }
}

void MainFrame::ClearStickyStatus() {
    sticky_status_.clear();
    sticky_status_timer_.Stop();
}

void MainFrame::OnStickyStatusTimeout(wxTimerEvent &) {
    ClearStickyStatus();
    RefreshStatusBar();
}

void MainFrame::SetStatusBarMessage(const wxString &text, bool sticky) {
    if (sticky) {
        sticky_status_ = text;
        /* Hold across RefreshAll / ephemeral updates until timeout or ClearStickyStatus. */
        sticky_status_timer_.StartOnce(kStickyStatusMs);
    } else if (sticky_status_timer_.IsRunning()) {
        /* Keep the sticky notice readable — ignore short-lived overwrites. */
        return;
    }
    if (SuiteStatusBar *sb = SuiteBar()) {
        sb->SetMainMessage(text);
    } else {
        SetStatusText(text);
    }
}

void MainFrame::SetAgentBusy(bool busy) {
    agent_busy_ = busy;
    if (toolbar_) {
        toolbar_->EnableTool(ID_MAKE, !busy);
        toolbar_->EnableTool(ID_EXECUTE, !busy);
        toolbar_->EnableTool(ID_START_RESUME, !busy);
        toolbar_->EnableTool(ID_BACK, !busy);
    }
    RefreshRunTools();
    RefreshNav();
}

bool MainFrame::QuietBatchActive() const { return batch_mode_; }

void MainFrame::NotifyUser(const wxString &title, const wxString &message) {
    const std::string t = title.utf8_str().data() ? std::string(title.utf8_str().data()) : "";
    const std::string m = message.utf8_str().data() ? std::string(message.utf8_str().data()) : "";
    append_log(1, "notify: " + t + " | " + m);
    if (!show_desktop_notification(title, message)) {
        append_log(0, "notify: desktop toast failed (org.freedesktop.Notifications)");
    }
    SetStatusBarMessage(message, true);
}

void MainFrame::NotifyBatchStep(const SopStep *step, const wxString &action,
                                const wxString &happened) {
    /* Title: step identity + human title. Body: action + what just happened. */
    wxString title = wxString::FromUTF8("sopwin");
    if (step) {
        const std::string id = sop_step_id(*step);
        const std::string dt = step->display_title();
        title = dt.empty() ? wxString::FromUTF8(id)
                           : wxString::Format(wxString::FromUTF8("%s — %s"),
                                             wxString::FromUTF8(id), wxString::FromUTF8(dt));
    }
    wxString body = happened;
    if (!action.empty() && !happened.empty()) {
        body = wxString::Format(wxString::FromUTF8("%s: %s"), action, happened);
    } else if (!action.empty()) {
        body = action;
    }
    NotifyUser(title, body);
}

void MainFrame::NotifyStepResult(const wxString &verb, const SopStep *step) {
    /* Result-oriented toast: "Copied: Ensure Layout" (not "advanced to …"). */
    wxString desc = wxString::FromUTF8("(unknown)");
    if (step) {
        const std::string dt = step->display_title();
        desc = dt.empty() ? wxString::FromUTF8(sop_step_id(*step)) : wxString::FromUTF8(dt);
    }
    const wxString body =
        wxString::Format(wxString::FromUTF8("%s: %s"), verb, desc);
    if (QuietBatchActive()) {
        NotifyUser(wxString::FromUTF8("sopwin"), body);
    } else {
        SetStatusBarMessage(body, true);
    }
}

void MainFrame::NotifyShellCompletions() {
    std::set<std::string> now_running;
    for (const auto &kv : engine_->definition().steps) {
        const std::string &id = kv.first;
        if (engine_->is_shell_running(id)) {
            now_running.insert(id);
        }
    }
    for (const std::string &id : shell_running_ids_) {
        if (now_running.count(id)) {
            continue;
        }
        if (!engine_->definition().steps.count(id)) {
            continue;
        }
        const SopStep &step = engine_->definition().steps.at(id);
        if (step.status == SopStepStatus::Complete) {
            NotifyStepResult(wxString::FromUTF8("Succeeded to run"), &step);
        } else if (step.status == SopStepStatus::Error) {
            NotifyStepResult(wxString::FromUTF8("Failed to run"), &step);
        }
    }
    shell_running_ids_.swap(now_running);
}

void MainFrame::FollowCurrentStep(bool force_scroll) {
    preview_mode_ = false;
    preview_step_id_.clear();
    const std::string sid = engine_->current_step_id();
    if (sid.empty() || !graph_) {
        return;
    }
    graph_->SetSelectedStep(sid);
    CallAfter([this, sid, force_scroll]() {
        if (!graph_) {
            return;
        }
        graph_->ScrollToStepId(sid, false, force_scroll);
    });
}

bool MainFrame::ResolveStepInteractions(const SopStep &step, std::string *resolved_body) {
    const std::string prior = find_nearest_chat_response(
        engine_->definition(), engine_->active_steps(), engine_->current_index(),
        engine_->options().project_dir);
    const SopExprContext expr_ctx =
        make_expr_context(engine_->options().sop_dir, engine_->options().project_dir);
    auto selects = parse_selects(step.body);
    auto optionals = parse_optionals(step.body);
    auto inputs = parse_inputs(step.body);
    if (selects.empty() && optionals.empty() && inputs.empty()) {
        *resolved_body =
            expand_step_exprs(expand_response_token(step.body, prior), expr_ctx);
        return true;
    }

    /* Document order: ask in start-offset order. */
    enum class AskKind { Select, Optional, Input };
    struct Ask {
        AskKind kind = AskKind::Select;
        size_t index = 0;
        size_t start = 0;
    };
    std::vector<Ask> asks;
    for (size_t i = 0; i < selects.size(); i++) {
        asks.push_back(Ask{AskKind::Select, i, selects[i].start});
    }
    for (size_t i = 0; i < optionals.size(); i++) {
        asks.push_back(Ask{AskKind::Optional, i, optionals[i].start});
    }
    for (size_t i = 0; i < inputs.size(); i++) {
        asks.push_back(Ask{AskKind::Input, i, inputs[i].start});
    }
    std::sort(asks.begin(), asks.end(),
              [](const Ask &a, const Ask &b) { return a.start < b.start; });

    std::vector<int> select_answers(selects.size(), 0);
    std::vector<bool> optional_include(optionals.size(), false);
    std::vector<std::string> input_values(inputs.size());
    for (size_t i = 0; i < inputs.size(); i++) {
        input_values[i] = inputs[i].body;
    }

    if (QuietBatchActive()) {
        /* Quiet defaults: first select; skip optionals; input inner default. */
        for (size_t i = 0; i < selects.size(); i++) {
            select_answers[i] = 0;
        }
        for (size_t i = 0; i < optionals.size(); i++) {
            optional_include[i] = false;
        }
        *resolved_body = expand_step_exprs(
            apply_step_interactions(step.body, selects, select_answers, optionals,
                                    optional_include, inputs, input_values, prior),
            expr_ctx);
        append_log(1, "batch: step interactions used defaults (first select / skip optional / "
                      "input default)");
        return true;
    }

    for (const Ask &ask : asks) {
        if (ask.kind == AskKind::Select) {
            const auto &sel = selects[ask.index];
            wxArrayString choices;
            for (const auto &opt : sel.options) {
                const std::string shown = expand_response_token(opt.text, prior);
                const wxString label = wxString::FromUTF8(
                    shown.size() > 120 ? shown.substr(0, 117) + "..." : shown);
                choices.Add(label);
            }
            if (choices.empty()) {
                select_answers[ask.index] = 0;
                continue;
            }
            wxSingleChoiceDialog dlg(this, wxString::FromUTF8(sel.title),
                                     wxString::FromUTF8("Step interaction"), choices);
            dlg.SetSelection(0);
            if (dlg.ShowModal() != wxID_OK) {
                return false;
            }
            select_answers[ask.index] = dlg.GetSelection();
        } else if (ask.kind == AskKind::Optional) {
            const auto &opt = optionals[ask.index];
            const wxString preview = wxString::FromUTF8(
                opt.body.size() > 400 ? opt.body.substr(0, 397) + "..." : opt.body);
            const int rc = wxMessageBox(
                preview.empty() ? wxString::FromUTF8("Include this optional section in the prompt?")
                                : preview,
                wxString::FromUTF8(opt.title), wxYES_NO | wxCANCEL | wxICON_QUESTION, this);
            if (rc == wxCANCEL) {
                return false;
            }
            optional_include[ask.index] = (rc == wxYES);
        } else {
            const auto &inp = inputs[ask.index];
            wxDialog dlg(this, wxID_ANY, wxString::FromUTF8(inp.title), wxDefaultPosition,
                         wxSize(560, 360), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
            auto *root = new wxBoxSizer(wxVERTICAL);
            root->Add(new wxStaticText(&dlg, wxID_ANY, wxString::FromUTF8(inp.title)), 0,
                      wxALL | wxEXPAND, 8);
            auto *text = new wxTextCtrl(
                &dlg, wxID_ANY, wxString::FromUTF8(expand_response_token(inp.body, prior)),
                wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_RICH2);
            root->Add(text, 1, wxLEFT | wxRIGHT | wxEXPAND, 8);
            auto *btns = dlg.CreateButtonSizer(wxOK | wxCANCEL);
            if (btns) {
                root->Add(btns, 0, wxALL | wxEXPAND, 8);
            }
            dlg.SetSizer(root);
            centre_on_same_display(&dlg, this);
            if (dlg.ShowModal() != wxID_OK) {
                return false;
            }
            input_values[ask.index] = text->GetValue().ToUTF8().data();
        }
    }

    *resolved_body = expand_step_exprs(
        apply_step_interactions(step.body, selects, select_answers, optionals, optional_include,
                                inputs, input_values, prior),
        expr_ctx);
    return true;
}

MainFrame::GuiNote MainFrame::TryFinishBatchPasteStep(const SopStep &step) {
    /* ok+message = finished; !ok+empty = no input (skip); !ok+message = error. */
    GuiNote note;
    namespace fs = std::filesystem;
    const std::string step_id = sop_step_id(step);
    const std::string &project = engine_->options().project_dir;
    const std::string &stage = engine_->options().stage_dir;

    const auto expected = expected_files_for_step(step);
    if (!stage.empty() && !expected.empty()) {
        auto claimed = claim_stage_files(project, stage, expected);
        for (const auto &m : claimed.moved) {
            append_log(1, "batch stage: " + m);
        }
    }

    if (!step.save_as.empty()) {
        std::error_code ec;
        const fs::path dest = fs::path(project) / step.save_as;
        if (fs::is_regular_file(dest, ec)) {
            const auto sz = fs::file_size(dest, ec);
            if (!ec && sz > 0) {
                engine_->mark_complete(step_id, true);
                note.ok = true;
                note.message = wxString::Format(
                    wxString::FromUTF8("finished pending paste — Save-As present (%s)."),
                    wxString::FromUTF8(step.save_as));
                append_log(1, "batch paste finish: Save-As present " + step.save_as);
                return note;
            }
        }
    }

    ensure_sop_incoming_dir(nullptr);
    auto consumed = try_consume_sop_incoming(project, step);
    if (!consumed.ready) {
        append_log(2, "batch paste finish: no input yet for " + step_id + " — skip");
        return note; /* skip */
    }
    if (!consumed.ok && consumed.response_text.empty() && consumed.append_count == 0) {
        note.message = wxString::FromUTF8(consumed.message);
        return note;
    }
    std::vector<SopGptAttachment> empty;
    auto saved = save_gpt_response(project, step, consumed.response_text, empty);
    if (!saved.ok && consumed.response_text.empty() && consumed.append_count > 0) {
        engine_->mark_complete(step_id, true);
        note.ok = true;
        note.message = wxString::FromUTF8(consumed.message);
        append_log(1, consumed.message);
        return note;
    }
    if (!saved.ok) {
        note.message = wxString::FromUTF8(saved.message);
        append_log(0, saved.message);
        return note;
    }
    auto applied = engine_->apply_gpt_save_result(step_id, saved);
    append_log(applied.ok ? 1 : 0, applied.message);
    note.ok = applied.ok;
    note.message = wxString::Format(wxString::FromUTF8("finished pending paste — %s"),
                                    wxString::FromUTF8(applied.message));
    return note;
}

void MainFrame::FlushPendingBatchPastes() {
    if (!QuietBatchActive() || batch_pending_paste_ids_.empty()) {
        return;
    }
    std::vector<std::string> ids(batch_pending_paste_ids_.begin(), batch_pending_paste_ids_.end());
    for (const std::string &sid : ids) {
        if (!engine_->definition().steps.count(sid)) {
            batch_pending_paste_ids_.erase(sid);
            continue;
        }
        const SopStep &step = engine_->definition().steps.at(sid);
        const GuiNote note = TryFinishBatchPasteStep(step);
        if (note.ok) {
            batch_pending_paste_ids_.erase(sid);
            if (!note.message.empty()) {
                NotifyBatchStep(&step, wxString::FromUTF8("Make"), note.message);
            }
        } else if (!note.message.empty()) {
            /* Error claiming — do not block Make; keep pending for retry. */
            append_log(0, "batch pending " + sid + ": " +
                              std::string(note.message.utf8_str().data()
                                              ? note.message.utf8_str().data()
                                              : ""));
            NotifyBatchStep(&step, wxString::FromUTF8("Make"), note.message);
        } else {
            /* No input yet — skip, never wait; try again on a later Make. */
            append_log(1, "batch pending " + sid + ": no input — skip");
        }
    }
}

MainFrame::GuiNote MainFrame::RunAgentFlowBatch(const SopStep &step, const std::string &prompt) {
    GuiNote note;
    const std::string step_id = sop_step_id(step);
    const bool is_paste = step.is_paste_get() || step.role == SopRole::Chat ||
                          step.role == SopRole::Figm;
    const bool is_code = step.is_code();
    const std::string clip =
        clipboard_text_for_step(copy_title_only_, step.display_title(), prompt);
    append_log(1, "batch-agent: begin " + step_id +
                      (is_code ? " code" : is_paste ? " paste" : " other") +
                      " prompt_bytes=" + std::to_string(prompt.size()) +
                      (copy_title_only_ ? " copy=title" : " copy=prompt"));

    if (is_code) {
        if (!copy_text_to_clipboard(wxString::FromUTF8(clip))) {
            note.message = wxString::FromUTF8("failed to copy prompt to clipboard.");
            return note;
        }
        size_t lines = 0;
        size_t chars = 0;
        count_text_stats(wxString::FromUTF8(clip), lines, chars);
        engine_->mark_complete(step_id, true);
        note.ok = true;
        if (copy_title_only_) {
            note.message = wxString::Format(
                wxString::FromUTF8(
                    "copied title to clipboard (%zu chars). Paste into Code, then Make."),
                chars);
        } else {
            note.message = wxString::Format(
                wxString::FromUTF8(
                    "copied prompt to clipboard (%zu lines, %zu chars). Paste into Code, then Make."),
                lines, chars);
        }
        append_log(1, "batch code: clipboard copied, step marked complete");
        return note;
    }

    if (is_paste) {
        GuiNote finished = TryFinishBatchPasteStep(step);
        if (finished.ok) {
            batch_pending_paste_ids_.erase(step_id);
            return finished;
        }
        if (!finished.message.empty()) {
            return finished; /* claim error */
        }

        if (!copy_text_to_clipboard(wxString::FromUTF8(clip))) {
            note.message = wxString::FromUTF8("failed to copy prompt to clipboard.");
            return note;
        }
        size_t lines = 0;
        size_t chars = 0;
        count_text_stats(wxString::FromUTF8(clip), lines, chars);
        /* Batch: copy + advance now; claim incoming on a later Make if present. */
        engine_->mark_complete(step_id, true);
        batch_pending_paste_ids_.insert(step_id);
        const std::string drop_name =
            step.save_as.empty() ? std::string("response.md")
                                 : std::filesystem::path(step.save_as).filename().string();
        note.ok = true;
        if (copy_title_only_) {
            note.message = wxString::Format(
                wxString::FromUTF8(
                    "copied title to clipboard (%zu chars). "
                    "Drop %s into /tmp/incoming (or %s); next Make will claim it."),
                chars, wxString::FromUTF8(drop_name),
                wxString::FromUTF8(step.save_as.empty() ? drop_name : step.save_as));
        } else {
            note.message = wxString::Format(
                wxString::FromUTF8(
                    "copied prompt to clipboard (%zu lines, %zu chars). "
                    "Drop %s into /tmp/incoming (or %s); next Make will claim it."),
                lines, chars, wxString::FromUTF8(drop_name),
                wxString::FromUTF8(step.save_as.empty() ? drop_name : step.save_as));
        }
        append_log(1, "batch paste: clipboard copied, pending claim " + step_id);
        return note;
    }

    note.message = wxString::FromUTF8("Batch mode has no quiet path for this role.");
    return note;
}

MainFrame::GuiNote MainFrame::RunAgentFlow(const SopStep &step) {
    GuiNote note;
    if (agent_busy_) {
        note.message = wxString::FromUTF8("An agent is already running.");
        return note;
    }
    std::string prompt;
    if (!ResolveStepInteractions(step, &prompt)) {
        note.message = wxString::FromUTF8("Step interaction cancelled.");
        return note;
    }

    if (QuietBatchActive() &&
        (step.is_paste_get() || step.is_code() || step.role == SopRole::Chat ||
         step.role == SopRole::Figm)) {
        append_log(2, "agent: quiet batch path for " + sop_step_id(step));
        return RunAgentFlowBatch(step, prompt);
    }
    append_log(2, "agent: dialog path for " + sop_step_id(step));

    const SopAgents agents = load_agents(engine_->options().project_dir);
    const std::string cmdline = agent_cmdline_for_role(agents, step.role_slug);
    if (cmdline.empty()) {
        note.message = wxString::FromUTF8("No agent configured for this role.");
        return note;
    }

    const std::string step_id = sop_step_id(step);
    agent_step_id_ = step_id;
    SetAgentBusy(true);
    SetStatusBarMessage(wxString::FromUTF8("Running agent…"));
    append_log(1, "agent: " + cmdline);

    const std::string project_dir = engine_->options().project_dir;
    const std::string sop_dir = engine_->options().sop_dir;
    const int loglevel = engine_->options().verbose;
    const bool is_paste = step.is_paste_get() || step.role == SopRole::Chat ||
                          step.role == SopRole::Figm;
    const bool is_code = step.is_code();
    const SopInteraction interaction = step.interaction;
    SopStep step_copy = step;
    const std::string parent_display = encode_display_geometry(this);
    setenv("SOP_PARENT_DISPLAY", parent_display.c_str(), 1);

    std::thread([this, step_id, cmdline, prompt, project_dir, sop_dir, loglevel, is_paste, is_code,
                 interaction, step_copy]() {
        std::string agent_log;
        auto result = run_agent_blocking(project_dir, sop_dir, step_copy, cmdline, prompt, loglevel,
                                         nullptr, nullptr, &agent_log);
        CallAfter([this, step_id, result, agent_log, is_paste, is_code, interaction, step_copy]() {
            if (!agent_log.empty()) {
                append_log(2, agent_log);
            }
            if (!result.ok) {
                SetStatusBarMessage(wxString::FromUTF8(result.message), true);
                append_log(0, result.message);
                SetAgentBusy(false);
                agent_step_id_.clear();
                RefreshAll();
                return;
            }
            if (is_paste) {
                std::vector<SopGptAttachment> empty;
                auto saved =
                    save_gpt_response(engine_->options().project_dir, step_copy, result.response_text, empty);
                if (!saved.ok && result.response_text.empty()) {
                    /* confirm-style empty ok for stage-only */
                    engine_->mark_complete(step_id, true);
                    SetStatusBarMessage(wxString::FromUTF8("Agent finished (no response body)."), true);
                } else {
                    auto applied = engine_->apply_gpt_save_result(step_id, saved);
                    append_log(applied.ok ? 1 : 0, applied.message);
                    SetStatusBarMessage(wxString::FromUTF8(applied.message), true);
                    if (applied.ok && interaction == SopInteraction::Select) {
                        SopRenderResponseDialog render(this, saved);
                        centre_on_same_display(&render, this);
                        render.ShowModal();
                    }
                }
            } else if (is_code) {
                engine_->mark_complete(step_id, true);
                SetStatusBarMessage(wxString::FromUTF8("Code agent finished."), true);
                append_log(1, "code agent complete");
            } else {
                engine_->mark_complete(step_id, true);
                SetStatusBarMessage(wxString::FromUTF8(result.message), true);
            }
            SetAgentBusy(false);
            agent_step_id_.clear();
            RefreshAll();
        });
    }).detach();
    note.ok = true;
    note.message = wxString::FromUTF8("Running agent…");
    return note;
}

bool MainFrame::MaybeOpenChatAgentForCurrent() {
    const SopStep *step = engine_->step_at(engine_->current_index());
    if (!step || !step->is_paste_get()) {
        return false;
    }
    const std::string sid = engine_->current_step_id();
    if (engine_->is_complete(sid)) {
        return false;
    }
    /* RunAgentFlow already picks batch vs dialog from QuietBatchActive(). */
    const GuiNote note = RunAgentFlow(*step);
    if (note.ok) {
        NotifyStepResult(wxString::FromUTF8("Copied"), step);
    } else if (QuietBatchActive() && !note.message.empty()) {
        NotifyBatchStep(step, wxString::FromUTF8("Make"), note.message);
    }
    RefreshAll();
    return note.ok;
}

bool MainFrame::CopyStepPrompt(const SopStep &step, wxString *err) {
    if (!step.is_prompt_copy()) {
        if (err) {
            *err = wxString::FromUTF8("This step has no prompt to copy.");
        }
        return false;
    }
    std::string prompt_body;
    if (!ResolveStepInteractions(step, &prompt_body)) {
        if (err) {
            *err = wxString::FromUTF8("Step interaction cancelled.");
        }
        return false;
    }
    const wxString text = wxString::FromUTF8(
        clipboard_text_for_step(copy_title_only_, step.display_title(), prompt_body));
    if (!copy_text_to_clipboard(text)) {
        const wxString msg = wxString::FromUTF8("Clipboard copy failed.");
        if (err) {
            *err = msg;
        }
        return false;
    }
    size_t lines = 0;
    size_t chars = 0;
    count_text_stats(text, lines, chars);
    if (copy_title_only_) {
        SetStatusBarMessage(wxString::Format(
                                wxString::FromUTF8("Title copied to the clipboard: %zu chars."), chars),
                            true);
        append_log(1, "title copied to clipboard");
    } else {
        SetStatusBarMessage(wxString::Format(
                                wxString::FromUTF8(
                                    "Prompt has been copied to the clipboard: %zu lines, %zu chars."),
                                lines, chars),
                            true);
        append_log(1, "prompt copied to clipboard");
    }
    return true;
}

void MainFrame::RunStepAction(const std::string &step_id, bool force) {
    if (agent_busy_) {
        return;
    }
    if (!engine_->definition().steps.count(step_id)) {
        return;
    }
    const SopStep &step = engine_->definition().steps.at(step_id);
    if (step.is_paste_get() || step.is_code() || step.is_prompt_copy()) {
        RunAgentFlow(step);
        RefreshAll();
        return;
    }
    if (step.is_user()) {
        SetStatusBarMessage(wxString::FromUTF8("Complete this user step, then Make."));
        append_log(1, "user step: complete manually, then Make");
        RefreshAll();
        return;
    }
    if (engine_->execute_step(step_id, force)) {
        append_log(1, force ? "re-executed step" : "executed step");
        if (engine_->is_shell_running(step_id)) {
            SetStatusBarMessage(wxString::FromUTF8("Shell script is running…"));
        }
    }
    RefreshAll();
}

void MainFrame::DoExecute(bool force) {
    if (engine_->current_index() >= engine_->active_steps().size()) {
        return;
    }
    RunStepAction(engine_->active_steps()[engine_->current_index()], force);
}

void MainFrame::DoCopy() {
    const SopStep *step = engine_->step_at(engine_->current_index());
    if (!step) {
        return;
    }
    if (step->is_paste_get() || step->is_code()) {
        const GuiNote note = RunAgentFlow(*step);
        if (note.ok) {
            NotifyStepResult(wxString::FromUTF8("Copied"), step);
        } else if (!note.message.empty()) {
            if (QuietBatchActive()) {
                NotifyBatchStep(step, wxString::FromUTF8("Copy"), note.message);
            } else {
                SetStatusBarMessage(note.message, true);
            }
        }
        RefreshAll();
        return;
    }
    wxString err;
    if (!CopyStepPrompt(*step, &err)) {
        NotifyUser(wxString::FromUTF8("Copy"), err);
    }
    RefreshProgressBar();
    RefreshStepView();
    RefreshNav();
    RefreshStatusBar();
}

void MainFrame::RefreshProgressBar() {
    const size_t total = engine_->active_steps().size();
    const size_t current = engine_->current_index();
    int pct = 0;
    wxString label;
    std::string step_id;
    if (current < engine_->active_steps().size()) {
        step_id = engine_->active_steps()[current];
    }
    const double shell_pct =
        step_id.empty() ? -1.0 : engine_->shell_progress_pct(step_id);
    if (shell_pct >= 0.0 && engine_->is_shell_running(step_id)) {
        pct = static_cast<int>(shell_pct + 0.5);
        if (pct > 100) {
            pct = 100;
        }
        const std::string shell_label = engine_->shell_progress_label(step_id);
        if (!shell_label.empty()) {
            label = wxString::FromUTF8(shell_label);
        } else {
            label = wxString::Format("%.0f%%", shell_pct);
        }
    } else if (total > 0) {
        pct = static_cast<int>(current * 100 / total);
        label = wxString::Format("%zu / %zu", current + 1, total);
    } else {
        label = wxString::FromUTF8("0 / 0");
    }
    progress_gauge_->SetValue(pct);
    progress_label_->SetLabel(label);
    if (graph_layout_dirty_) {
        graph_->Rebuild();
        graph_layout_dirty_ = false;
    } else {
        graph_->SyncNodeStates();
    }
    graph_->SetCurrentIndex(current);
    const bool current_changed = step_id != last_current_step_id_;
    last_current_step_id_ = step_id;
    /* Auto-scroll only when the running step changes (Back/Next/Start/…),
     * and ScrollToStepId itself no-ops if the node is already in view. */
    if (current_changed && !step_id.empty()) {
        CallAfter([this, step_id]() {
            if (!graph_) {
                return;
            }
            graph_->ScrollToStepId(step_id, false);
        });
    }
}

void MainFrame::PreviewStep(const std::string &step_id) {
    const auto &def = engine_->definition();
    const auto it = def.steps.find(step_id);
    if (it == def.steps.end()) {
        return;
    }
    const SopStep &step = it->second;
    preview_mode_ = true;
    preview_step_id_ = step_id;

    role_icon_->SetBitmap(role_icon(step, wxSize(28, 28)));
    role_label_->SetLabel(wxString::Format(wxString::FromUTF8("%s  ·  %s"),
                                           wxString::FromUTF8(step_id),
                                           wxString::FromUTF8(step.role_label())));
    title_label_->SetLabel(wxString::FromUTF8(step.display_title()));
    desc_label_->SetLabel(wxString::FromUTF8(step.description));
    status_label_->SetLabel(status_text(step));
    status_label_->SetForegroundColour(status_colour(step));
    body_view_->SetValue(wxString::FromUTF8(step.body));
    Layout();
}

void MainFrame::PreviewJoin(const SopGraphJoin &join) {
    preview_mode_ = true;
    preview_step_id_.clear();

    wxString kind;
    switch (join.join_kind) {
    case SopJoinKind::MultiParent:
        kind = wxString::FromUTF8("Multi-parent join");
        break;
    case SopJoinKind::Placeholder:
        kind = wxString::FromUTF8("Placeholder join");
        break;
    case SopJoinKind::ShareReduced:
        kind = wxString::FromUTF8("Share-reduced join");
        break;
    case SopJoinKind::ConJoin:
        kind = wxString::FromUTF8("Con-join");
        break;
    }

    wxString id_list;
    if (!join.member_ids.empty()) {
        for (size_t i = 0; i < join.member_ids.size(); i++) {
            if (i) {
                id_list += ", ";
            }
            id_list += wxString::FromUTF8(join.member_ids[i]);
        }
    } else {
        id_list = wxString::FromUTF8(join.id);
    }

    role_icon_->SetBitmap(tabler_icon("info-circle", wxSize(28, 28)));
    role_label_->SetLabel(wxString::Format(wxString::FromUTF8("%s  ·  joining node"), kind));
    title_label_->SetLabel(id_list);
    desc_label_->SetLabel(wxString::FromUTF8("id: list of actual nodes"));
    status_label_->SetLabel(kind);
    status_label_->SetForegroundColour(ios_muted());

    wxString body;
    body += wxString::FromUTF8("id:\n");
    body += id_list;
    body += wxString::FromUTF8("\n\ncontent:\n");
    if (!join.title_text.empty()) {
        body += join.title_text;
    } else {
        body += wxString::FromUTF8("(no titles)");
    }
    body_view_->SetValue(body);
    Layout();
}

void MainFrame::RefreshStepView() {
    /* Keep graph-click preview across engine notify → RefreshAll (otherwise
     * content flashes back to the run location, e.g. 001a). */
    if (preview_mode_ && !preview_step_id_.empty()) {
        const std::string keep = preview_step_id_;
        PreviewStep(keep);
        return;
    }
    preview_mode_ = false;
    preview_step_id_.clear();
    const SopStep *step = engine_->step_at(engine_->current_index());
    if (!step) {
        return;
    }

    const std::string step_id = engine_->current_step_id();
    role_icon_->SetBitmap(role_icon(*step, wxSize(28, 28)));
    role_label_->SetLabel(wxString::Format(wxString::FromUTF8("%s  ·  %s"),
                                           wxString::FromUTF8(step_id),
                                           wxString::FromUTF8(step->role_label())));
    title_label_->SetLabel(wxString::FromUTF8(step->display_title()));
    desc_label_->SetLabel(wxString::FromUTF8(step->description));
    status_label_->SetLabel(status_text(*step));
    status_label_->SetForegroundColour(status_colour(*step));
    body_view_->SetValue(wxString::FromUTF8(step->body));
    Layout();
}

void MainFrame::RefreshStatusBar() {
    if (!sticky_status_.empty() && sticky_status_timer_.IsRunning()) {
        if (SuiteStatusBar *sb = SuiteBar()) {
            sb->SetMainMessage(sticky_status_);
        } else {
            SetStatusText(sticky_status_);
        }
        return;
    }
    ClearStickyStatus();
    const SopStep *step = engine_->step_at(engine_->current_index());
    /* Non-sticky: show live step status (do not clear a concurrent sticky via the
     * bool=false path — sticky already cleared above when timer expired). */
    if (SuiteStatusBar *sb = SuiteBar()) {
        sb->SetMainMessage(status_bar_text(step, engine_));
    } else {
        SetStatusText(status_bar_text(step, engine_));
    }
}

void MainFrame::RefreshActionTool() {
    if (!toolbar_) {
        return;
    }
    const SopStep *step = engine_->step_at(engine_->current_index());

    wxString label = wxString::FromUTF8("Execute");
    const char *icon = "bolt"; /* distinct from Run (player-play) */
    wxString help = wxString::FromUTF8("Run this step and stay here (Ctrl+Enter)");
    wxString menu_label = wxString::FromUTF8("&Execute\tCtrl-Enter");

    if (step && step->is_paste_get()) {
        label = wxString::FromUTF8("Get");
        icon = "download";
        help = step->is_figm_get()
                   ? wxString::FromUTF8("Copy prompt for Figma Make (Ctrl+Enter)")
                   : wxString::FromUTF8("Copy prompt and open Paste Response (Ctrl+Enter)");
        menu_label = wxString::FromUTF8("&Get\tCtrl-Enter");
    } else if (step && step->is_codex()) {
        label = wxString::FromUTF8("Code");
        icon = "copy";
        help = wxString::FromUTF8("Run code agent (Ctrl+Enter)");
        menu_label = wxString::FromUTF8("&Code\tCtrl-Enter");
    }

    int pos = toolbar_->GetToolPos(ID_EXECUTE);
    if (pos == wxNOT_FOUND) {
        pos = static_cast<int>(toolbar_->GetToolsCount());
    } else {
        toolbar_->DeleteTool(ID_EXECUTE);
    }
    /* Drop legacy ID_COPY tool if a prior build left it. */
    if (toolbar_->GetToolPos(ID_COPY) != wxNOT_FOUND) {
        toolbar_->DeleteTool(ID_COPY);
    }

    toolbar_->InsertTool(pos, ID_EXECUTE, label, tabler_icon(icon, wxSize(24, 24)), wxNullBitmap, wxITEM_NORMAL,
                         help);
    toolbar_->Realize();

    if (action_menu_item_) {
        action_menu_item_->SetItemLabel(menu_label);
    }
}

void MainFrame::RefreshRunTools() {
    if (!toolbar_) {
        return;
    }
    const bool running = engine_->auto_run_state() == SopAutoRunState::Running;
    const std::string sid = engine_->current_step_id();
    const bool shell_running = !sid.empty() && engine_->is_shell_running(sid);
    toolbar_->EnableTool(ID_START_RESUME, !running);
    toolbar_->EnableTool(ID_PAUSE, running);
    toolbar_->EnableTool(ID_STOP, shell_running);
    if (GetMenuBar()) {
        GetMenuBar()->Enable(ID_START_RESUME, !running);
        GetMenuBar()->Enable(ID_PAUSE, running);
        GetMenuBar()->Enable(ID_STOP, shell_running);
    }
}

void MainFrame::RefreshNav() {
    if (toolbar_) {
        const bool has_step = engine_->current_index() < engine_->active_steps().size();
        const bool enable = has_step && !agent_busy_;
        toolbar_->EnableTool(ID_MAKE, enable);
        toolbar_->EnableTool(ID_EXECUTE, !agent_busy_);
        toolbar_->EnableTool(ID_START_RESUME, !agent_busy_ && engine_->auto_run_state() != SopAutoRunState::Running);
        if (GetMenuBar()) {
            GetMenuBar()->Enable(ID_MAKE, enable);
            GetMenuBar()->Enable(ID_EXECUTE, !agent_busy_);
            GetMenuBar()->Enable(ID_BACK, !agent_busy_ && engine_->current_index() > 0);
            GetMenuBar()->Enable(ID_START_RESUME, !agent_busy_);
        }
    }
    RefreshRunTools();
    RefreshActionTool();
}

/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/main_frame.hpp"
#include "gui/theme.hpp"
#include "gui/notify.hpp"
#include "gui/help_dialogs.hpp"
#include "gui/paste_response_dialog.hpp"
#include "gui/render_response_dialog.hpp"
#include "engine/batch_incoming.hpp"
#include "engine/project.hpp"
#include "engine/stage_files.hpp"
#include "util/paths.hpp"

#include <wx/wx.h>
#include <wx/filedlg.h>
#include <wx/textdlg.h>
#include <wx/scrolwin.h>
#include <wx/statline.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>

#include "config.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <functional>
#include <string>

#include "gui/command_ids.hpp"

void MainFrame::SetGraphVisible(bool visible) {
    show_graph_ = visible;
    if (view_menu_) {
        view_menu_->Check(ID_SHOW_GRAPH, visible);
    }
    if (graph_detached_frame_) {
        graph_detached_frame_->Show(visible);
        if (visible) {
            graph_detached_frame_->Raise();
        }
        return;
    }
    if (!splitter_ || !graph_pane_ || !main_pane_) {
        return;
    }
    if (visible) {
        graph_pane_->Show();
        if (graph_) {
            graph_->Show();
        }
        if (!splitter_->IsSplit()) {
            splitter_->SplitHorizontally(graph_pane_, main_pane_, graph_split_sash_);
        }
    } else {
        if (splitter_->IsSplit()) {
            graph_split_sash_ = splitter_->GetSashPosition();
            splitter_->Unsplit(graph_pane_);
        }
        graph_pane_->Hide();
        if (graph_) {
            graph_->Hide();
        }
    }
    RelayoutMainPanes();
    if (toolbar_) {
        toolbar_->Raise();
        toolbar_->Refresh(true);
    }
    Refresh(true);
    Update();
}

void MainFrame::SetLoggingVisible(bool visible) {
    /* Keep the graph sash untouched: only re-layout the work area (detail|log).
     * Calling RelayoutMainPanes() here re-SetSize'd content_panel and caused a
     * gap above the graph after show/hide cycles. */
    const int saved_graph_sash =
        (splitter_ && splitter_->IsSplit()) ? splitter_->GetSashPosition() : graph_split_sash_;
    if (saved_graph_sash > 0) {
        graph_split_sash_ = saved_graph_sash;
    }

    show_log_ = visible;
    if (view_menu_) {
        view_menu_->Check(ID_SHOW_LOG, visible);
    }
    if (log_view_->IsDetached()) {
        log_view_->SetLoggingVisible(visible);
    } else if (work_splitter_ && detail_pane_ && log_host_) {
        if (visible) {
            log_host_->Show();
            log_view_->SetLoggingVisible(true);
            if (!work_splitter_->IsSplit()) {
                const int client_w = std::max(work_splitter_->GetClientSize().x, 400);
                int sash = log_split_sash_;
                if (sash < 0) {
                    sash = std::max(120, client_w + sash); /* sash = width - |log_split_sash_| */
                }
                sash = std::clamp(sash, 120, std::max(120, client_w - 120));
                work_splitter_->SplitVertically(detail_pane_, log_host_, sash);
            }
        } else {
            if (work_splitter_->IsSplit()) {
                log_split_sash_ = work_splitter_->GetSashPosition();
                work_splitter_->Unsplit(log_host_);
            }
            log_host_->Hide();
            log_view_->SetLoggingVisible(false);
        }
        if (detail_pane_) {
            detail_pane_->Layout();
        }
        if (main_pane_) {
            main_pane_->Layout();
        }
        work_splitter_->Layout();
        work_splitter_->UpdateSize();
    }
    if (splitter_ && splitter_->IsSplit()) {
        const int client_h = splitter_->GetClientSize().y;
        const int min_pane = splitter_->GetMinimumPaneSize();
        if (graph_split_sash_ <= 0 && client_h > min_pane * 2) {
            graph_split_sash_ = client_h / 2;
        }
        if (graph_split_sash_ > 0) {
            ignore_graph_sash_event_ = true;
            splitter_->SetSashPosition(graph_split_sash_);
            ignore_graph_sash_event_ = false;
        }
    }
}

void MainFrame::ToggleGraphDetach() {
    if (graph_detached_frame_) {
        AttachGraphPane();
        return;
    }
    DetachGraphPane();
}

void MainFrame::DetachGraphPane() {
    if (graph_detached_frame_ || !splitter_ || !splitter_->IsSplit()) {
        return;
    }
    graph_split_sash_ = splitter_->GetSashPosition();
    splitter_->Unsplit(graph_pane_);

    graph_detached_frame_ =
        new wxFrame(nullptr, wxID_ANY, wxString::FromUTF8("sopwin — Graph"), wxDefaultPosition, wxSize(900, 520));
    graph_detached_frame_->SetBackgroundColour(ios_bg());
    auto *frame_sizer = new wxBoxSizer(wxVERTICAL);
    graph_pane_->Reparent(graph_detached_frame_);
    frame_sizer->Add(graph_pane_, 1, wxEXPAND);
    graph_detached_frame_->SetSizer(frame_sizer);
    graph_detached_frame_->Bind(wxEVT_CLOSE_WINDOW, &MainFrame::OnGraphDetachedClose, this);
    graph_detached_frame_->Show(true);
    UpdateDetachButton(graph_detach_btn_, graph_pane_, true);
    RelayoutMainPanes();
}

void MainFrame::AttachGraphPane() {
    if (!graph_detached_frame_) {
        return;
    }
    graph_detached_frame_->Unbind(wxEVT_CLOSE_WINDOW, &MainFrame::OnGraphDetachedClose, this);
    graph_pane_->Reparent(splitter_);
    graph_detached_frame_->Hide();
    graph_detached_frame_->Destroy();
    graph_detached_frame_ = nullptr;
    UpdateDetachButton(graph_detach_btn_, graph_pane_, false);
    if (show_graph_) {
        graph_pane_->Show();
        splitter_->SplitHorizontally(graph_pane_, main_pane_, graph_split_sash_);
    } else {
        graph_pane_->Hide();
    }
    RelayoutMainPanes();
}

void MainFrame::DetachLogPane() {
    SetLoggingVisible(true);
    if (log_view_->IsDetached()) {
        return;
    }
    log_view_->Detach();
    if (work_splitter_ && work_splitter_->IsSplit()) {
        log_split_sash_ = work_splitter_->GetSashPosition();
        work_splitter_->Unsplit(log_host_);
    }
    log_host_->Hide();
    UpdateDetachButton(log_detach_btn_, log_host_, true);
    RelayoutMainPanes();
}

void MainFrame::ReattachLogPane() {
    if (!log_view_->IsDetached()) {
        return;
    }
    log_view_->AttachTo(log_host_, log_host_sizer_);
    UpdateDetachButton(log_detach_btn_, log_host_, false);
    if (show_log_) {
        SetLoggingVisible(true);
    } else {
        log_host_->Hide();
        RelayoutMainPanes();
    }
}

void MainFrame::ToggleLogDetach() {
    if (log_view_->IsDetached()) {
        ReattachLogPane();
    } else {
        DetachLogPane();
    }
}

void MainFrame::RefreshAll() {
    RefreshProgressBar();
    RefreshStepView();
    RefreshNav();
    RefreshStatusBar();
}

void MainFrame::StartStageWatcher() {
    if (stage_watcher_) {
        stage_watcher_->stop();
        stage_watcher_.reset();
    }
    const std::string &stage = engine_->options().stage_dir;
    if (stage.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(stage, ec);
    stage_watcher_ = std::make_unique<SopStageWatcher>();
    stage_watcher_->start(stage, [this]() {
        if (auto *app = wxTheApp) {
            app->CallAfter([this]() { OnStageDirChanged(); });
        }
    });
    append_log(1, "watching stagedir " + stage);
}

void MainFrame::OnStageDirChanged() {
    const SopStep *step = engine_->step_at(engine_->current_index());
    if (!step) {
        return;
    }
    const auto expected = expected_files_for_step(*step);
    if (expected.empty()) {
        return;
    }
    auto claimed =
        claim_stage_files(engine_->options().project_dir, engine_->options().stage_dir, expected);
    if (!claimed.moved.empty()) {
        for (const auto &m : claimed.moved) {
            append_log(1, "stage: " + m);
        }
        SetStatusBarMessage(wxString::FromUTF8(claimed.message), true);
        RefreshAll();
    }
}

bool MainFrame::DrainStageOrPromptExtras(const SopStep *step, wxString *note) {
    const std::string &stage = engine_->options().stage_dir;
    if (stage.empty()) {
        return true;
    }
    std::vector<std::string> expected;
    if (step) {
        expected = expected_files_for_step(*step);
        if (!expected.empty()) {
            auto claimed = claim_stage_files(engine_->options().project_dir, stage, expected);
            for (const auto &m : claimed.moved) {
                append_log(1, "stage: " + m);
            }
        }
    }
    auto extras = list_stage_basenames(stage);
    if (extras.empty()) {
        return true;
    }

    if (QuietBatchActive()) {
        std::string err;
        if (!move_stage_extras_to_pending(engine_->options().project_dir, stage, &err)) {
            if (note) {
                *note = wxString::FromUTF8(err.empty() ? "Failed to move stagedir extras." : err);
            }
            return false;
        }
        append_log(1, "batch: moved stage extras to sop/pending/");
        if (note) {
            *note = wxString::FromUTF8("Batch mode: stagedir extras moved to sop/pending/.");
        }
        return list_stage_basenames(stage).empty();
    }

    wxString list;
    for (const auto &n : extras) {
        list += wxString::FromUTF8("• ") + wxString::FromUTF8(n) + wxString::FromUTF8("\n");
    }
    const wxString msg =
        wxString::FromUTF8("stagedir 还有多余文件，本步骤不能前进：\n\n") + list +
        wxString::FromUTF8("\n选择处理方式：\n"
                           "是 = 全部移入 sop/pending/\n"
                           "否 = 删除多余文件\n"
                           "取消 = 取消前进");
    const int rc = wxMessageBox(msg, wxString::FromUTF8("stagedir extras"),
                                wxYES_NO | wxCANCEL | wxICON_WARNING, this);
    std::string err;
    if (rc == wxYES) {
        if (!move_stage_extras_to_pending(engine_->options().project_dir, stage, &err)) {
            wxMessageBox(wxString::FromUTF8(err), wxString::FromUTF8("Move failed"), wxOK | wxICON_ERROR,
                         this);
            return false;
        }
        append_log(1, "moved stage extras to sop/pending/");
        return list_stage_basenames(stage).empty();
    }
    if (rc == wxNO) {
        if (!delete_stage_extras(stage, &err)) {
            wxMessageBox(wxString::FromUTF8(err), wxString::FromUTF8("Delete failed"), wxOK | wxICON_ERROR,
                         this);
            return false;
        }
        append_log(1, "deleted stage extras");
        return list_stage_basenames(stage).empty();
    }
    SetStatusBarMessage(wxString::FromUTF8("Advance cancelled: stagedir still has files."), true);
    return false;
}

void MainFrame::DoBack(bool from_hotkey) {
    /* Global hotkeys must not Raise / steal focus (same as Make). */
    (void)from_hotkey;
    if (agent_busy_) {
        if (from_hotkey || QuietBatchActive()) {
            const SopStep *cur = engine_->step_at(engine_->current_index());
            NotifyBatchStep(cur, wxString::FromUTF8("Back"),
                            wxString::FromUTF8("busy — agent still running; try again later."));
        }
        return;
    }
    ClearStickyStatus();
    const std::string prev = engine_->current_step_id();
    engine_->retreat();
    const std::string now = engine_->current_step_id();
    FollowCurrentStep(true);
    RefreshAll();
    if (from_hotkey || QuietBatchActive()) {
        const SopStep *cur = engine_->step_at(engine_->current_index());
        NotifyBatchStep(cur, wxString::FromUTF8("Back"),
                        wxString::Format(wxString::FromUTF8("moved %s → %s."),
                                         wxString::FromUTF8(prev.empty() ? "(start)" : prev),
                                         wxString::FromUTF8(now.empty() ? "(start)" : now)));
    }
}

void MainFrame::DoMake(bool /*from_hotkey*/) {
    /* GUI owns toasts: helpers return GuiNote / status; we notify execution results. */
    ClearStickyStatus();
    const SopStep *step0 = engine_->step_at(engine_->current_index());
    const std::string sid0 = engine_->current_step_id();
    append_log(1, std::string("make: begin sid=") + (sid0.empty() ? "(none)" : sid0) +
                      " batch=" + (QuietBatchActive() ? "on" : "off") +
                      " busy=" + (agent_busy_ ? "yes" : "no"));

    /* Finish earlier chat/paste claims if /tmp/incoming (etc.) arrived; else skip. */
    FlushPendingBatchPastes();

    auto toast_status = [this](const SopStep *s, const wxString &happened) {
        if (happened.empty()) {
            return;
        }
        if (!QuietBatchActive()) {
            SetStatusBarMessage(happened, true);
            return;
        }
        NotifyBatchStep(s, wxString::FromUTF8("Make"), happened);
    };

    if (agent_busy_) {
        NotifyBatchStep(step0, wxString::FromUTF8("Make"),
                        wxString::FromUTF8("busy — agent still running; try again later."));
        return;
    }

    auto after_advance = [this]() {
        FollowCurrentStep(true);
        RefreshAll();
        /* No "advanced to …" toast — notify the work result instead (Copied / Succeeded). */
        MaybeOpenChatAgentForCurrent();
    };

    auto drain_or_toast = [this, &toast_status](const SopStep *s) -> bool {
        wxString drain_note;
        if (DrainStageOrPromptExtras(s, &drain_note)) {
            if (!drain_note.empty()) {
                toast_status(s, drain_note);
            }
            return true;
        }
        toast_status(s, drain_note.empty()
                            ? wxString::FromUTF8("blocked — stagedir still has extras.")
                            : drain_note);
        return false;
    };

    const SopStep *step = engine_->step_at(engine_->current_index());
    if (step && step->is_paste_get()) {
        const std::string sid = engine_->current_step_id();
        const bool was_complete = engine_->is_complete(sid);
        append_log(2, "make: paste/chat path complete=" +
                          std::string(was_complete ? "yes" : "no"));
        /* Batch: always (re)copy even when already complete — otherwise a later
         * Make advanced with a stale/empty clipboard. Non-batch: dialog only if
         * incomplete. */
        if (!was_complete || QuietBatchActive()) {
            const GuiNote note = RunAgentFlow(*step);
            if (note.ok) {
                NotifyStepResult(wxString::FromUTF8("Copied"), step);
            } else {
                toast_status(step, note.message.empty()
                                       ? wxString::FromUTF8("chat/paste step did not complete.")
                                       : note.message);
            }
            RefreshAll();
            if (!note.ok) {
                append_log(1, "make: paste agent flow failed/cancelled");
                return;
            }
            if (!engine_->is_complete(sid)) {
                append_log(1, "make: paste still incomplete");
                return;
            }
            if (was_complete) {
                append_log(1, "make: re-copied clipboard for completed " + sid);
            }
        }
        if (!drain_or_toast(step)) {
            RefreshAll();
            return;
        }
        if (engine_->advance()) {
            append_log(1, "make: advanced from " + sid + " → " + engine_->current_step_id());
            after_advance();
        } else {
            append_log(1, "make: advance() failed at " + sid);
            RefreshAll();
            toast_status(step, wxString::FromUTF8("could not advance from this step."));
        }
        return;
    }

    if (step && step->is_code()) {
        const std::string sid = engine_->current_step_id();
        const bool was_complete = engine_->is_complete(sid);
        append_log(2, "make: code path complete=" +
                          std::string(was_complete ? "yes" : "no"));
        if (!was_complete || QuietBatchActive()) {
            const GuiNote note = RunAgentFlow(*step);
            if (note.ok) {
                NotifyStepResult(wxString::FromUTF8("Copied"), step);
            } else {
                toast_status(step, note.message.empty()
                                       ? wxString::FromUTF8("code step did not complete.")
                                       : note.message);
            }
            RefreshAll();
            if (!note.ok) {
                append_log(1, "make: code agent flow failed/cancelled");
                return;
            }
            if (!engine_->is_complete(sid)) {
                append_log(1, "make: code still incomplete");
                return;
            }
            if (was_complete) {
                append_log(1, "make: re-copied clipboard for completed " + sid);
            }
        }
        if (!drain_or_toast(step)) {
            RefreshAll();
            return;
        }
        if (engine_->advance()) {
            append_log(1, "make: advanced from " + sid + " → " + engine_->current_step_id());
            after_advance();
        } else {
            append_log(1, "make: advance() failed at " + sid);
            RefreshAll();
            toast_status(step, wxString::FromUTF8("could not advance from this step."));
        }
        return;
    }

    if (!drain_or_toast(step)) {
        RefreshAll();
        return;
    }
    const std::string before = engine_->current_step_id();
    const SopStep *before_step = step;
    if (engine_->try_advance_with_run()) {
        if (engine_->current_step_id() != before) {
            append_log(1, "make: advanced from " + before + " → " + engine_->current_step_id());
            after_advance();
        } else {
            /* Shell started — result toast fires from NotifyShellCompletions. */
            if (!before.empty()) {
                shell_running_ids_.insert(before);
            }
            FollowCurrentStep(true);
            RefreshAll();
            append_log(1, "make: started/running shell at " + before);
            SetStatusBarMessage(wxString::FromUTF8("Shell script is running…"));
        }
    } else {
        FollowCurrentStep(false);
        RefreshAll();
        const SopStep *cur = engine_->step_at(engine_->current_index());
        if (cur && engine_->is_shell_running(engine_->current_step_id())) {
            append_log(1, "make: still running " + engine_->current_step_id());
            SetStatusBarMessage(wxString::FromUTF8("Shell still running…"));
        } else if (cur && cur->status == SopStepStatus::Error) {
            append_log(0, "make: step error at " + engine_->current_step_id());
            NotifyStepResult(wxString::FromUTF8("Failed to run"), before_step ? before_step : cur);
        } else {
            append_log(1, "make: no progress at " + before);
            toast_status(cur, wxString::FromUTF8("no progress — check step status."));
        }
    }
}

void MainFrame::OnBack(wxCommandEvent &) { DoBack(false); }

void MainFrame::OnMake(wxCommandEvent &) {
    append_log(2, "make: GUI OnMake");
    DoMake(false);
}

void MainFrame::OnBatchMode(wxCommandEvent & /*evt*/) {
    batch_mode_ = !batch_mode_;
    if (GetMenuBar()) {
        GetMenuBar()->Check(ID_BATCH_MODE, batch_mode_);
    }
    ensure_sop_incoming_dir(nullptr);
    append_log(1, batch_mode_ ? "batch mode enabled" : "batch mode disabled");
    const wxString detail =
        batch_mode_ ? wxString::FromUTF8(
                          "no dialogs; Code copies prompt to clipboard; chat uses /tmp/incoming.")
                    : wxString::FromUTF8("dialogs restored.");
    const wxString status =
        wxString::Format(wxString::FromUTF8("%s Batch mode — %s"),
                         batch_mode_ ? wxString::FromUTF8("Enabled") : wxString::FromUTF8("Disabled"),
                         detail);
    NotifyUser(wxString::FromUTF8("Batch"), status);
    /* NotifyUser also sets sticky; re-assert full wording after toast. */
    SetStatusBarMessage(status, true);
}

void MainFrame::OnCopyTitleOnly(wxCommandEvent &evt) {
    copy_title_only_ = evt.IsChecked();
    if (GetMenuBar()) {
        GetMenuBar()->Check(ID_COPY_TITLE_ONLY, copy_title_only_);
    }
    append_log(1, copy_title_only_ ? "copy title only enabled" : "copy title only disabled");
    const wxString detail =
        copy_title_only_ ? wxString::FromUTF8("clipboard gets step title only.")
                         : wxString::FromUTF8("clipboard gets the full prompt.");
    SetStatusBarMessage(
        wxString::Format(wxString::FromUTF8("%s Copy title only — %s"),
                         copy_title_only_ ? wxString::FromUTF8("Enabled")
                                          : wxString::FromUTF8("Disabled"),
                         detail),
        true);
}

void MainFrame::OnHotkeyBack(wxCommandEvent &) { DoBack(true); }

void MainFrame::OnHotkeyHome(wxCommandEvent &) { DoResetProcess(true); }

void MainFrame::OnResetProcess(wxCommandEvent &) { DoResetProcess(false); }

void MainFrame::DoResetProcess(bool from_hotkey) {
    (void)from_hotkey;
    if (agent_busy_) {
        SetStatusBarMessage(wxString::FromUTF8("Cannot reset while an agent is running."), true);
        return;
    }
    const std::string before = engine_->current_step_id();
    if (!engine_->reset_process_to_origin()) {
        const std::string ref = engine_->options().origin_ref.empty()
                                    ? std::string("(start)")
                                    : engine_->options().origin_ref;
        SetStatusBarMessage(wxString::Format(wxString::FromUTF8("Origin not found: %s"),
                                             wxString::FromUTF8(ref)),
                            true);
        if (from_hotkey || QuietBatchActive()) {
            NotifyBatchStep(engine_->step_at(engine_->current_index()),
                            wxString::FromUTF8("Reset"),
                            wxString::FromUTF8("origin not found"));
        }
        return;
    }
    graph_layout_dirty_ = true;
    RefreshAll();
    const std::string now = engine_->current_step_id();
    const wxString msg =
        wxString::Format(wxString::FromUTF8("Process reset to %s."),
                         wxString::FromUTF8(now.empty() ? "(start)" : now));
    SetStatusBarMessage(msg, true);
    append_log(1, "reset process: " + (before.empty() ? std::string("(none)") : before) + " → " +
                      (now.empty() ? std::string("(start)") : now));
    if (from_hotkey || QuietBatchActive()) {
        NotifyBatchStep(engine_->step_at(engine_->current_index()), wxString::FromUTF8("Reset"),
                        msg);
    }
}

void MainFrame::OnHotkeyMake(wxCommandEvent &) {
    /* Do not Raise — stay in the user’s current window; toast reports result. */
    append_log(2, "make: global hotkey OnHotkeyMake");
    DoMake(true);
}

void MainFrame::OnExecute(wxCommandEvent &) {
    if (agent_busy_) {
        return;
    }
    const SopStep *step = engine_->step_at(engine_->current_index());
    if (step && (step->is_paste_get() || step->is_code() || step->is_prompt_copy())) {
        DoCopy();
        return;
    }
    DoExecute(true);
}

void MainFrame::OnCopy(wxCommandEvent &) { DoCopy(); }

void MainFrame::NotifyAutoRunGuiState() {
    /* Engine only logs; batch GUI builds the toast when pause/finish is new. */
    if (!QuietBatchActive()) {
        last_auto_run_state_ = engine_->auto_run_state();
        return;
    }

    const SopAutoRunState st = engine_->auto_run_state();
    const std::string sid = engine_->current_step_id();
    const SopStep *cur = engine_->step_at(engine_->current_index());

    if (st == SopAutoRunState::Paused) {
        if (last_auto_run_state_ == SopAutoRunState::Paused && sid == last_auto_run_toast_sid_) {
            return;
        }
        last_auto_run_state_ = st;
        last_auto_run_toast_sid_ = sid;
        wxString happened;
        if (cur && cur->is_code()) {
            happened = wxString::FromUTF8(
                "paused on Code — press Make to copy the prompt to the clipboard.");
        } else if (cur && cur->is_paste_get()) {
            happened = wxString::FromUTF8(
                "paused on chat/paste — press Make to copy prompt or claim response.");
        } else if (cur && cur->is_user()) {
            happened = wxString::FromUTF8("paused on manual step — Make/Run when ready.");
        } else if (cur && cur->status == SopStepStatus::Error) {
            happened = wxString::FromUTF8("paused on step error.");
        } else {
            happened = wxString::FromUTF8("paused.");
        }
        NotifyBatchStep(cur, wxString::FromUTF8("Auto-run"), happened);
        return;
    }

    if (st == SopAutoRunState::Idle && last_auto_run_state_ == SopAutoRunState::Running) {
        last_auto_run_state_ = st;
        last_auto_run_toast_sid_.clear();
        NotifyBatchStep(cur, wxString::FromUTF8("Auto-run"),
                        wxString::FromUTF8("finished."));
        return;
    }

    if (st != last_auto_run_state_) {
        last_auto_run_state_ = st;
        if (st != SopAutoRunState::Paused) {
            last_auto_run_toast_sid_.clear();
        }
    }
}

void MainFrame::OnStartResume(wxCommandEvent &) {
    if (engine_->auto_run_state() == SopAutoRunState::Running) {
        return;
    }
    engine_->start_auto_run();
    NotifyAutoRunGuiState();
    RefreshAll();
}

void MainFrame::OnPause(wxCommandEvent &) {
    engine_->pause_auto_run();
    NotifyAutoRunGuiState();
    RefreshAll();
}

void MainFrame::OnStop(wxCommandEvent &) {
    const std::string sid = engine_->current_step_id();
    if (sid.empty() || !engine_->is_shell_running(sid)) {
        SetStatusBarMessage(wxString::FromUTF8("No running step to stop."), true);
        RefreshNav();
        return;
    }
    engine_->stop_shell(sid);
    SetStatusBarMessage(wxString::FromUTF8("Stop requested for the current step."), true);
    RefreshAll();
}

void MainFrame::OnGraphDetachedClose(wxCloseEvent &evt) {
    evt.Veto();
    AttachGraphPane();
}

void MainFrame::OnToggleGraph(wxCommandEvent &) { SetGraphVisible(!show_graph_); }

void MainFrame::OnToggleLog(wxCommandEvent &) { SetLoggingVisible(!show_log_); }

void MainFrame::SetDesignMode(bool enabled) {
    design_mode_ = enabled;
    if (view_menu_) {
        view_menu_->Check(ID_DESIGN_MODE, enabled);
    }
    if (graph_) {
        graph_->SetDesignMode(enabled);
    }
    SetStatusBarMessage(enabled ? wxString::FromUTF8("Design mode on — drag nodes to rearrange.")
                                : wxString::FromUTF8("Design mode off — auto layout restored."),
                        true);
}

void MainFrame::OnToggleDesignMode(wxCommandEvent &) { SetDesignMode(!design_mode_); }

void MainFrame::RevealAllHiddenNodes() {
    if (graph_) {
        graph_->RevealAllHidden();
    }
}

void MainFrame::OnRevealHidden(wxCommandEvent &) { RevealAllHiddenNodes(); }

void MainFrame::OnShowExcluded(wxCommandEvent &evt) {
    const bool show = evt.IsChecked();
    if (GetMenuBar()) {
        GetMenuBar()->Check(ID_SHOW_EXCLUDED, show);
    }
    if (graph_) {
        graph_->SetShowExcludedNodes(show);
    }
}

void MainFrame::OnShowIgnored(wxCommandEvent &evt) {
    const bool show = evt.IsChecked();
    if (GetMenuBar()) {
        GetMenuBar()->Check(ID_SHOW_IGNORED, show);
    }
    if (graph_) {
        graph_->SetShowIgnoredNodes(show);
    }
}

void MainFrame::OnGraphSashChanging(wxSplitterEvent &evt) {
    if (ignore_graph_sash_event_) {
        return;
    }
    /* Live drag only — ignore layout-induced sash moves during window resize. */
    if (evt.GetSashPosition() > 0) {
        graph_split_sash_ = evt.GetSashPosition();
    }
}

void MainFrame::OnGraphSashChanged(wxSplitterEvent &evt) {
    if (ignore_graph_sash_event_) {
        return;
    }
    if (evt.GetSashPosition() > 0) {
        graph_split_sash_ = evt.GetSashPosition();
    }
}

void MainFrame::OnEngineUpdate() {
    /* Snapshot running shells before poll so completion toasts see prior state. */
    for (const auto &kv : engine_->definition().steps) {
        if (engine_->is_shell_running(kv.first)) {
            shell_running_ids_.insert(kv.first);
        }
    }
    engine_->poll_completion();
    NotifyShellCompletions();
    if (engine_->auto_run_state() == SopAutoRunState::Running) {
        engine_->tick_auto_run();
        for (const auto &kv : engine_->definition().steps) {
            if (engine_->is_shell_running(kv.first)) {
                shell_running_ids_.insert(kv.first);
            }
        }
    }
    NotifyAutoRunGuiState();
    RefreshAll();
}

void MainFrame::OnQuit(wxCommandEvent &) { Close(true); }

void MainFrame::OnOpenProject(wxCommandEvent &) {
    wxDirDialog dlg(this, wxString::FromUTF8("Open Project"), wxString::FromUTF8(engine_->options().project_dir),
                    wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
    if (dlg.ShowModal() != wxID_OK) {
        return;
    }
    engine_->set_project_dir(dlg.GetPath().ToUTF8().data());
    if (!engine_->load_sop()) {
        wxMessageBox(wxString::FromUTF8("Failed to load SOP from ") +
                         wxString::FromUTF8(engine_->options().sop_dir),
                     wxString::FromUTF8("sopwin"), wxOK | wxICON_ERROR);
        return;
    }
    graph_layout_dirty_ = true;
    ClearStickyStatus();
    UpdateWindowTitle();
    StartStageWatcher();
    RebuildConfigMenu();
    RefreshAll();
    SetStatusBarMessage(wxString::FromUTF8("Project opened."));
}

void MainFrame::OnSaveProject(wxCommandEvent &) {
    std::string err;
    if (!save_project_config(*engine_, &err)) {
        wxMessageBox(wxString::FromUTF8(err.empty() ? "Save failed." : err), wxString::FromUTF8("Save failed"),
                     wxOK | wxICON_ERROR);
        return;
    }
    SetStatusBarMessage(wxString::FromUTF8("Project status saved to sop/status."));
}

void MainFrame::OnRevertProject(wxCommandEvent &) {
    if (wxMessageBox(wxString::FromUTF8("Reload project state from the saved configuration file?"),
                     wxString::FromUTF8("Revert project"), wxYES_NO | wxICON_QUESTION) != wxYES) {
        return;
    }
    std::string err;
    if (!revert_project_config(*engine_, &err)) {
        wxMessageBox(wxString::FromUTF8(err.empty() ? "Revert failed." : err),
                     wxString::FromUTF8("Revert failed"), wxOK | wxICON_ERROR);
        return;
    }
    graph_layout_dirty_ = true;
    ClearStickyStatus();
    RefreshAll();
    SetStatusBarMessage(wxString::FromUTF8("Project reverted."));
}

void MainFrame::OnLoadSop(wxCommandEvent &) {
    wxDirDialog dlg(this, wxString::FromUTF8("Use SOP"), wxString::FromUTF8(engine_->options().sop_dir),
                    wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
    if (dlg.ShowModal() != wxID_OK) {
        return;
    }
    if (!engine_->reload_sop(dlg.GetPath().ToUTF8().data())) {
        wxMessageBox(wxString::FromUTF8("Failed to load SOP."), wxString::FromUTF8("Use SOP"), wxOK | wxICON_ERROR);
        return;
    }
    graph_layout_dirty_ = true;
    ClearStickyStatus();
    RebuildConfigMenu();
    RefreshAll();
    SyncVariantMenu();
    RefreshSuiteBadge();
    SetStatusBarMessage(wxString::FromUTF8("SOP loaded."));
}

void MainFrame::OnHelpShortcuts(wxCommandEvent &) { show_shortcuts_dialog(this); }

void MainFrame::OnHelpLegends(wxCommandEvent &) { show_legends_dialog(this); }

void MainFrame::OnHelpLicense(wxCommandEvent &) { show_license_dialog(this); }

void MainFrame::OnHelpAbout(wxCommandEvent &) { show_about_dialog(this); }

void MainFrame::SyncVariantMenu() {
    if (!variant_menu_) {
        return;
    }
    const std::string name = std::filesystem::path(engine_->options().sop_dir).filename().string();
    int id = ID_VARIANT_DEFAULT;
    if (name == "simple") {
        id = ID_VARIANT_SIMPLE;
    } else if (name == "zh_CN") {
        id = ID_VARIANT_ZH_CN;
    } else if (name == "ja") {
        id = ID_VARIANT_JA;
    }
    variant_menu_->Check(id, true);
}

std::string MainFrame::ConfigLabelLocale() const {
    const std::string name = std::filesystem::path(engine_->options().sop_dir).filename().string();
    /* Non-locale variants use English schema labels. */
    if (name == "default" || name == "simple") {
        return "";
    }
    return name;
}

void MainFrame::RebuildConfigMenu() {
    if (!config_menu_) {
        return;
    }
    while (config_menu_->GetMenuItemCount() > 0) {
        config_menu_->Destroy(config_menu_->FindItemByPosition(0));
    }
    variant_menu_ = nullptr;
    config_enum_names_.clear();
    config_bit_names_.clear();

    const SopSuiteSchema &schema = engine_->suite_schema();
    const std::string loc = ConfigLabelLocale();
    if (schema.empty()) {
        auto *item = config_menu_->Append(wxID_ANY, wxString::FromUTF8("(no suite schema)"));
        item->Enable(false);
    } else {
        /* Enum “Switch to next” items and bit leaves share Ctrl+1…9.
         * Reset to defaults is always Ctrl+0. */
        static const char kDigits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
        int accel_i = 0;
        auto next_accel_suffix = [&]() -> wxString {
            if (accel_i >= static_cast<int>(sizeof(kDigits))) {
                return {};
            }
            const char d = kDigits[accel_i++];
            return wxString::Format(wxString::FromUTF8("\tCtrl-%c"), d);
        };

        int ei = 0;
        for (const auto &kv : schema.enums) {
            if (ei >= ID_CONFIG_ENUM_CYCLE_COUNT) {
                break;
            }
            config_enum_names_.push_back(kv.first);
            auto *sub = new wxMenu();
            const auto cit = engine_->suite_config().enums.find(kv.first);
            const std::string cur = cit != engine_->suite_config().enums.end() ? cit->second : "";
            for (size_t vi = 0; vi < kv.second.size() && vi < static_cast<size_t>(ID_CONFIG_ENUM_STRIDE);
                 vi++) {
                const std::string &val = kv.second[vi];
                const int id = ID_CONFIG_ENUM_BASE + ei * ID_CONFIG_ENUM_STRIDE + static_cast<int>(vi);
                auto *ri = sub->AppendRadioItem(id, wxString::FromUTF8(suite_label(schema, val, loc)));
                if (val == cur) {
                    ri->Check(true);
                }
            }
            sub->AppendSeparator();
            sub->Append(ID_CONFIG_ENUM_CYCLE_BASE + ei,
                        wxString::FromUTF8("Switch to next") + next_accel_suffix());
            config_menu_->AppendSubMenu(sub, wxString::FromUTF8(suite_label(schema, kv.first, loc)));
            ei++;
        }
        if (!schema.enums.empty() && !schema.bits.empty()) {
            config_menu_->AppendSeparator();
        }
        int bi = 0;
        for (const std::string &bit : schema.bits) {
            if (bi >= 64) {
                break;
            }
            config_bit_names_.push_back(bit);
            const int id = ID_CONFIG_BIT_BASE + bi;
            wxString label = wxString::FromUTF8(suite_label(schema, bit, loc)) + next_accel_suffix();
            auto *ci = config_menu_->AppendCheckItem(id, label);
            const auto it = engine_->suite_config().bits.find(bit);
            ci->Check(it != engine_->suite_config().bits.end() && it->second);
            bi++;
        }
        config_menu_->AppendSeparator();
        config_menu_->Append(ID_CONFIG_RESET,
                             wxString::FromUTF8("Reset to defaults") + wxString::FromUTF8("\tCtrl-0"));
    }

    /* Variant pack switch — no keyboard accelerator. */
    if (config_menu_->GetMenuItemCount() > 0) {
        config_menu_->AppendSeparator();
    }
    variant_menu_ = new wxMenu();
    variant_menu_->AppendRadioItem(ID_VARIANT_DEFAULT, wxString::FromUTF8("English (default)"));
    variant_menu_->AppendRadioItem(ID_VARIANT_SIMPLE, wxString::FromUTF8("Simple (short)"));
    variant_menu_->AppendRadioItem(ID_VARIANT_ZH_CN, wxString::FromUTF8("简体中文 (Chinese)"));
    variant_menu_->AppendRadioItem(ID_VARIANT_JA, wxString::FromUTF8("Japanese (日本語)"));
    config_menu_->AppendSubMenu(variant_menu_, wxString::FromUTF8("Variant"));
    SyncVariantMenu();
}

void MainFrame::SyncConfigMenu() {
    if (!config_menu_ || (config_enum_names_.empty() && config_bit_names_.empty())) {
        RebuildConfigMenu();
        return;
    }
    const SopConfigState &cfg = engine_->suite_config();
    const SopSuiteSchema &schema = engine_->suite_schema();
    for (size_t ei = 0; ei < config_enum_names_.size(); ei++) {
        const std::string &ename = config_enum_names_[ei];
        const auto eit = schema.enums.find(ename);
        if (eit == schema.enums.end()) {
            continue;
        }
        const auto cit = cfg.enums.find(ename);
        const std::string cur = cit != cfg.enums.end() ? cit->second : "";
        for (size_t vi = 0; vi < eit->second.size(); vi++) {
            const int id = ID_CONFIG_ENUM_BASE + static_cast<int>(ei) * ID_CONFIG_ENUM_STRIDE +
                           static_cast<int>(vi);
            wxMenuItem *item = config_menu_->FindItem(id);
            if (item) {
                item->Check(eit->second[vi] == cur);
            }
        }
    }
    for (size_t bi = 0; bi < config_bit_names_.size(); bi++) {
        const int id = ID_CONFIG_BIT_BASE + static_cast<int>(bi);
        wxMenuItem *item = config_menu_->FindItem(id);
        if (!item) {
            continue;
        }
        const auto it = cfg.bits.find(config_bit_names_[bi]);
        item->Check(it != cfg.bits.end() && it->second);
    }
}

void MainFrame::OnConfigEnum(wxCommandEvent &evt) {
    const int id = evt.GetId();
    const int off = id - ID_CONFIG_ENUM_BASE;
    if (off < 0) {
        return;
    }
    const int ei = off / ID_CONFIG_ENUM_STRIDE;
    const int vi = off % ID_CONFIG_ENUM_STRIDE;
    if (ei < 0 || ei >= static_cast<int>(config_enum_names_.size())) {
        return;
    }
    const std::string &ename = config_enum_names_[static_cast<size_t>(ei)];
    const auto eit = engine_->suite_schema().enums.find(ename);
    if (eit == engine_->suite_schema().enums.end() || vi < 0 ||
        vi >= static_cast<int>(eit->second.size())) {
        return;
    }
    const std::string &value = eit->second[static_cast<size_t>(vi)];
    engine_->set_suite_enum(ename, value);
    graph_layout_dirty_ = true;
    RefreshAll();
    SyncConfigMenu();
    {
        const auto &schema = engine_->suite_schema();
        const std::string loc = ConfigLabelLocale();
        SetStatusBarMessage(
            wxString::Format(wxString::FromUTF8("%s → %s"),
                             wxString::FromUTF8(suite_label(schema, ename, loc)),
                             wxString::FromUTF8(suite_label(schema, value, loc))),
            true);
    }
}

void MainFrame::OnConfigEnumCycle(wxCommandEvent &evt) {
    const int ei = evt.GetId() - ID_CONFIG_ENUM_CYCLE_BASE;
    if (ei < 0 || ei >= static_cast<int>(config_enum_names_.size())) {
        return;
    }
    const std::string &ename = config_enum_names_[static_cast<size_t>(ei)];
    const auto eit = engine_->suite_schema().enums.find(ename);
    if (eit == engine_->suite_schema().enums.end() || eit->second.empty()) {
        return;
    }
    const auto cit = engine_->suite_config().enums.find(ename);
    const std::string cur = cit != engine_->suite_config().enums.end() ? cit->second : "";
    size_t ix = 0;
    for (size_t i = 0; i < eit->second.size(); i++) {
        if (eit->second[i] == cur) {
            ix = i;
            break;
        }
    }
    const size_t next = (ix + 1) % eit->second.size();
    const std::string &value = eit->second[next];
    engine_->set_suite_enum(ename, value);
    graph_layout_dirty_ = true;
    RefreshAll();
    SyncConfigMenu();
    {
        const auto &schema = engine_->suite_schema();
        const std::string loc = ConfigLabelLocale();
        SetStatusBarMessage(
            wxString::Format(wxString::FromUTF8("%s → %s"),
                             wxString::FromUTF8(suite_label(schema, ename, loc)),
                             wxString::FromUTF8(suite_label(schema, value, loc))),
            true);
    }
}

void MainFrame::OnConfigBit(wxCommandEvent &evt) {
    const int id = evt.GetId();
    const int bi = id - ID_CONFIG_BIT_BASE;
    if (bi < 0 || bi >= static_cast<int>(config_bit_names_.size())) {
        return;
    }
    const bool on = evt.IsChecked();
    const std::string &bit = config_bit_names_[static_cast<size_t>(bi)];
    engine_->set_suite_bit(bit, on);
    graph_layout_dirty_ = true;
    RefreshAll();
    SyncConfigMenu();
    {
        const auto &schema = engine_->suite_schema();
        const std::string loc = ConfigLabelLocale();
        SetStatusBarMessage(
            wxString::Format(wxString::FromUTF8("%s: %s"),
                             on ? wxString::FromUTF8("Enabled") : wxString::FromUTF8("Disabled"),
                             wxString::FromUTF8(suite_label(schema, bit, loc))),
            true);
    }
}

void MainFrame::OnConfigReset(wxCommandEvent &) {
    engine_->reset_suite_config_defaults();
    graph_layout_dirty_ = true;
    RefreshAll();
    SyncConfigMenu();
    SetStatusBarMessage(wxString::FromUTF8("Suite config reset to defaults."), true);
}

void MainFrame::SwitchVariant(const std::string &variant) {
#ifdef SOURCE_ROOT
    const std::string source_root = SOURCE_ROOT;
#else
    const std::string source_root = ".";
#endif
    const std::string pack = resolve_suite_variant(variant, engine_->options().sop_dir, source_root);
    if (pack.empty() || !std::filesystem::is_directory(pack)) {
        wxMessageBox(wxString::Format(wxString::FromUTF8("Suite variant \"%s\" was not found."),
                                      wxString::FromUTF8(variant)),
                     wxString::FromUTF8("Variant"), wxOK | wxICON_ERROR);
        SyncVariantMenu();
        return;
    }
    {
        std::error_code ec;
        if (std::filesystem::equivalent(pack, engine_->options().sop_dir, ec) && !ec) {
            SyncVariantMenu();
            return;
        }
    }
    if (!engine_->reload_sop(pack)) {
        wxMessageBox(wxString::FromUTF8("Failed to load SOP pack:\n") + wxString::FromUTF8(pack),
                     wxString::FromUTF8("Variant"), wxOK | wxICON_ERROR);
        SyncVariantMenu();
        return;
    }
    graph_layout_dirty_ = true;
    ClearStickyStatus();
    RefreshAll();
    RefreshSuiteBadge();
    SyncVariantMenu();
    RebuildConfigMenu();
    SetStatusBarMessage(wxString::Format(wxString::FromUTF8("Switched suite variant to %s."),
                                         wxString::FromUTF8(std::filesystem::path(pack).filename().string())),
                        true);
}

void MainFrame::OnVariant(wxCommandEvent &evt) {
    std::string variant = "default";
    if (evt.GetId() == ID_VARIANT_SIMPLE) {
        variant = "simple";
    } else if (evt.GetId() == ID_VARIANT_ZH_CN) {
        variant = "zh_CN";
    } else if (evt.GetId() == ID_VARIANT_JA) {
        variant = "ja";
    }
    SwitchVariant(variant);
}


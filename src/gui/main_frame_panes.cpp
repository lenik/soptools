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
#include <wx/artprov.h>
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
    if (splitter_ && splitter_->IsSplit() && graph_split_sash_ > 0) {
        ignore_graph_sash_event_ = true;
        splitter_->SetSashPosition(graph_split_sash_);
        ignore_graph_sash_event_ = false;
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

bool MainFrame::DrainStageOrPromptExtras(const SopStep *step) {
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
            NotifyUser(wxString::FromUTF8("sopwin"),
                       wxString::FromUTF8(err.empty() ? "Failed to move stagedir extras." : err));
            return false;
        }
        append_log(1, "batch: moved stage extras to sop/pending/");
        NotifyUser(wxString::FromUTF8("sopwin"),
                   wxString::FromUTF8("Batch mode: stagedir extras moved to sop/pending/."));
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
    if (agent_busy_) {
        return;
    }
    sticky_status_.clear();
    const std::string prev = engine_->current_step_id();
    engine_->retreat();
    const std::string now = engine_->current_step_id();
    RefreshAll();
    if (from_hotkey || QuietBatchActive()) {
        const wxString msg =
            wxString::Format(wxString::FromUTF8("Back: %s → %s"),
                             wxString::FromUTF8(prev.empty() ? "(start)" : prev),
                             wxString::FromUTF8(now.empty() ? "(start)" : now));
        NotifyUser(wxString::FromUTF8("sopwin"), msg);
        SetStatusBarMessage(msg, true);
    }
}

void MainFrame::DoMake(bool from_hotkey) {
    sticky_status_.clear();
    if (agent_busy_) {
        return;
    }
    if (from_hotkey) {
        force_batch_once_ = true;
    }

    const SopStep *step = engine_->step_at(engine_->current_index());
    if (step && step->is_paste_get()) {
        const std::string sid = engine_->current_step_id();
        if (!engine_->is_complete(sid)) {
            if (!RunAgentFlow(*step)) {
                force_batch_once_ = false;
                RefreshAll();
                return;
            }
            /* Agent runs async; Make advance continues after completion via user Make again,
             * or when already complete below. */
            force_batch_once_ = false;
            RefreshAll();
            return;
        }
        if (!DrainStageOrPromptExtras(step)) {
            force_batch_once_ = false;
            RefreshAll();
            return;
        }
        if (engine_->advance()) {
            RefreshAll();
            if (QuietBatchActive()) {
                NotifyUser(wxString::FromUTF8("sopwin"),
                           wxString::Format(wxString::FromUTF8("Advanced to %s"),
                                           wxString::FromUTF8(engine_->current_step_id())));
            }
            MaybeOpenChatAgentForCurrent();
        } else {
            RefreshAll();
        }
        force_batch_once_ = false;
        return;
    }

    if (step && step->is_code()) {
        if (!engine_->is_complete(engine_->current_step_id())) {
            if (!RunAgentFlow(*step)) {
                force_batch_once_ = false;
                RefreshAll();
                return;
            }
            force_batch_once_ = false;
            RefreshAll();
            return;
        }
        if (!DrainStageOrPromptExtras(step)) {
            force_batch_once_ = false;
            RefreshAll();
            return;
        }
        if (engine_->advance()) {
            RefreshAll();
            if (QuietBatchActive()) {
                NotifyUser(wxString::FromUTF8("sopwin"),
                           wxString::Format(wxString::FromUTF8("Advanced to %s"),
                                           wxString::FromUTF8(engine_->current_step_id())));
            }
            MaybeOpenChatAgentForCurrent();
        } else {
            RefreshAll();
        }
        force_batch_once_ = false;
        return;
    }

    if (!DrainStageOrPromptExtras(step)) {
        force_batch_once_ = false;
        RefreshAll();
        return;
    }
    if (engine_->try_advance_with_run()) {
        RefreshAll();
        if (QuietBatchActive()) {
            NotifyUser(wxString::FromUTF8("sopwin"),
                       wxString::Format(wxString::FromUTF8("Advanced to %s"),
                                       wxString::FromUTF8(engine_->current_step_id())));
        }
        MaybeOpenChatAgentForCurrent();
    }
    force_batch_once_ = false;
}

void MainFrame::OnBack(wxCommandEvent &) { DoBack(false); }

void MainFrame::OnMake(wxCommandEvent &) { DoMake(false); }

void MainFrame::OnBatchMode(wxCommandEvent &evt) {
    batch_mode_ = evt.IsChecked();
    ensure_sop_incoming_dir(nullptr);
    const wxString msg =
        batch_mode_ ? wxString::FromUTF8(
                          "Batch mode on — no dialogs; Code copies prompt; chat uses /tmp/incoming.")
                    : wxString::FromUTF8("Batch mode off — dialogs restored.");
    NotifyUser(wxString::FromUTF8("sopwin"), msg);
    SetStatusBarMessage(msg, true);
    append_log(1, batch_mode_ ? "batch mode enabled" : "batch mode disabled");
}

void MainFrame::OnHotkeyBack(wxCommandEvent &) { DoBack(true); }

void MainFrame::OnHotkeyMake(wxCommandEvent &) { DoMake(true); }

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

void MainFrame::OnStartResume(wxCommandEvent &) {
    if (engine_->auto_run_state() == SopAutoRunState::Running) {
        return;
    }
    engine_->start_auto_run();
    RefreshAll();
}

void MainFrame::OnPause(wxCommandEvent &) {
    engine_->pause_auto_run();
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
                                : wxString::FromUTF8("Design mode off — auto layout restored."));
}

void MainFrame::OnToggleDesignMode(wxCommandEvent &) { SetDesignMode(!design_mode_); }

void MainFrame::RevealAllHiddenNodes() {
    if (graph_) {
        graph_->RevealAllHidden();
    }
}

void MainFrame::OnRevealHidden(wxCommandEvent &) { RevealAllHiddenNodes(); }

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
    engine_->poll_completion();
    if (engine_->auto_run_state() == SopAutoRunState::Running) {
        engine_->tick_auto_run();
    }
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
    sticky_status_.clear();
    UpdateWindowTitle();
    StartStageWatcher();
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
    sticky_status_.clear();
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
    sticky_status_.clear();
    RefreshAll();
    SyncLanguageMenu();
    RefreshSuiteBadge();
    SetStatusBarMessage(wxString::FromUTF8("SOP loaded."));
}

void MainFrame::OnHelpShortcuts(wxCommandEvent &) { show_shortcuts_dialog(this); }

void MainFrame::OnHelpLicense(wxCommandEvent &) { show_license_dialog(this); }

void MainFrame::OnHelpAbout(wxCommandEvent &) { show_about_dialog(this); }

void MainFrame::SyncLanguageMenu() {
    if (!lang_menu_) {
        return;
    }
    const std::string name = std::filesystem::path(engine_->options().sop_dir).filename().string();
    int id = ID_LANG_EN;
    if (name == "zh_CN") {
        id = ID_LANG_ZH_CN;
    } else if (name == "ja") {
        id = ID_LANG_JA;
    }
    lang_menu_->Check(id, true);
}

std::string MainFrame::ConfigLabelLocale() const {
    const std::string name = std::filesystem::path(engine_->options().sop_dir).filename().string();
    return name == "default" ? "" : name;
}

void MainFrame::RebuildConfigMenu() {
    if (!config_menu_) {
        return;
    }
    while (config_menu_->GetMenuItemCount() > 0) {
        config_menu_->Destroy(config_menu_->FindItemByPosition(0));
    }
    config_enum_names_.clear();
    config_bit_names_.clear();

    const SopSuiteSchema &schema = engine_->suite_schema();
    const std::string loc = ConfigLabelLocale();
    if (schema.empty()) {
        auto *item = config_menu_->Append(wxID_ANY, wxString::FromUTF8("(no suite schema)"));
        item->Enable(false);
        return;
    }

    int ei = 0;
    for (const auto &kv : schema.enums) {
        if (ei >= 32) {
            break;
        }
        config_enum_names_.push_back(kv.first);
        auto *sub = new wxMenu();
        const auto cit = engine_->suite_config().enums.find(kv.first);
        const std::string cur = cit != engine_->suite_config().enums.end() ? cit->second : "";
        for (size_t vi = 0; vi < kv.second.size() && vi < static_cast<size_t>(ID_CONFIG_ENUM_STRIDE); vi++) {
            const std::string &val = kv.second[vi];
            const int id = ID_CONFIG_ENUM_BASE + ei * ID_CONFIG_ENUM_STRIDE + static_cast<int>(vi);
            auto *ri = sub->AppendRadioItem(id, wxString::FromUTF8(suite_label(schema, val, loc)));
            if (val == cur) {
                ri->Check(true);
            }
        }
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
        auto *ci = config_menu_->AppendCheckItem(id, wxString::FromUTF8(suite_label(schema, bit, loc)));
        const auto it = engine_->suite_config().bits.find(bit);
        ci->Check(it != engine_->suite_config().bits.end() && it->second);
        bi++;
    }
    config_menu_->AppendSeparator();
    config_menu_->Append(ID_CONFIG_RESET, wxString::FromUTF8("Reset to defaults"));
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
    engine_->set_suite_enum(ename, eit->second[static_cast<size_t>(vi)]);
    graph_layout_dirty_ = true;
    RefreshAll();
    SyncConfigMenu();
}

void MainFrame::OnConfigBit(wxCommandEvent &evt) {
    const int id = evt.GetId();
    const int bi = id - ID_CONFIG_BIT_BASE;
    if (bi < 0 || bi >= static_cast<int>(config_bit_names_.size())) {
        return;
    }
    const bool on = evt.IsChecked();
    engine_->set_suite_bit(config_bit_names_[static_cast<size_t>(bi)], on);
    graph_layout_dirty_ = true;
    RefreshAll();
    SyncConfigMenu();
}

void MainFrame::OnConfigReset(wxCommandEvent &) {
    engine_->reset_suite_config_defaults();
    graph_layout_dirty_ = true;
    RefreshAll();
    SyncConfigMenu();
    SetStatusBarMessage(wxString::FromUTF8("Suite config reset to defaults."), true);
}

void MainFrame::SwitchLanguagePack(const std::string &lang) {
#ifdef SOURCE_ROOT
    const std::string source_root = SOURCE_ROOT;
#else
    const std::string source_root = ".";
#endif
    const std::string branch = (lang == "en") ? "default" : lang;
    const std::string pack = resolve_suite_branch(branch, engine_->options().sop_dir, source_root);
    if (pack.empty() || !std::filesystem::is_directory(pack)) {
        wxMessageBox(wxString::Format(wxString::FromUTF8("Suite branch \"%s\" was not found."),
                                      wxString::FromUTF8(branch)),
                     wxString::FromUTF8("Language"), wxOK | wxICON_ERROR);
        SyncLanguageMenu();
        return;
    }
    {
        std::error_code ec;
        if (std::filesystem::equivalent(pack, engine_->options().sop_dir, ec) && !ec) {
            SyncLanguageMenu();
            return;
        }
    }
    if (!engine_->reload_sop(pack)) {
        wxMessageBox(wxString::FromUTF8("Failed to load SOP pack:\n") + wxString::FromUTF8(pack),
                     wxString::FromUTF8("Language"), wxOK | wxICON_ERROR);
        SyncLanguageMenu();
        return;
    }
    graph_layout_dirty_ = true;
    sticky_status_.clear();
    RefreshAll();
    RefreshSuiteBadge();
    SyncLanguageMenu();
    RebuildConfigMenu();
    SetStatusBarMessage(wxString::Format(wxString::FromUTF8("Switched suite branch to %s."),
                                         wxString::FromUTF8(std::filesystem::path(pack).filename().string())),
                        true);
}

void MainFrame::OnLanguagePack(wxCommandEvent &evt) {
    std::string lang = "en";
    if (evt.GetId() == ID_LANG_ZH_CN) {
        lang = "zh_CN";
    } else if (evt.GetId() == ID_LANG_JA) {
        lang = "ja";
    }
    SwitchLanguagePack(lang);
}


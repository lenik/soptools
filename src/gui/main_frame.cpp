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
#include "gui/suite_status_bar.hpp"
#include "engine/batch_incoming.hpp"
#include "engine/project.hpp"
#include "util/suite_meta.hpp"

#include <wx/wx.h>
#include <wx/filedlg.h>
#include <wx/textdlg.h>
#include <wx/scrolwin.h>
#include <wx/statline.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>

#include "config.h"

#include <fstream>
#include <functional>
#include <sstream>

#include "gui/command_ids.hpp"


MainFrame::MainFrame(SopEngine *engine)
    : wxFrame(nullptr, wxID_ANY, wxString::FromUTF8("sopwin"), wxDefaultPosition, wxSize(1020, 820)),
      engine_(engine) {
    SetBackgroundColour(ios_bg());
    sticky_status_timer_.SetOwner(this);
    Bind(wxEVT_TIMER, &MainFrame::OnStickyStatusTimeout, this, sticky_status_timer_.GetId());
    CreateMenu();
    CreateAppToolBar();
    SetStatusBar(new SuiteStatusBar(this));
    SetStatusBarMessage(wxString::FromUTF8("Ready"));
    CreateUi();
    SetupAccelerators();
    RefreshSuiteBadge();
    engine_->set_log_fn([this](int level, const std::string &msg) { append_log(level, msg); });
    engine_->set_notify_fn([this]() {
        if (auto *app = wxTheApp) {
            app->CallAfter([this]() { OnEngineUpdate(); });
        }
    });
    if (!engine_->load_sop()) {
        wxMessageBox(wxString::FromUTF8("Failed to load SOP from ") +
                         wxString::FromUTF8(engine_->options().sop_dir),
                     wxString::FromUTF8("sopwin"), wxOK | wxICON_ERROR);
    }
    /* Config menu was built before load_sop — rebuild now that schema is loaded. */
    RebuildConfigMenu();
    graph_layout_dirty_ = true;
    graph_->SetStepSelectHandler([this](const std::string &step_id) {
        graph_->SetSelectedStep(step_id);
        PreviewStep(step_id);
    });
    graph_->SetJoinSelectHandler([this](const SopGraphJoin &join) { PreviewJoin(join); });
    graph_->SetMoveToHandler([this](const std::string &step_id, size_t path_index) {
        engine_->set_current_index(path_index);
        RefreshAll();
        SetStatusBarMessage(wxString::Format(wxString::FromUTF8("Location set to %s."),
                                             wxString::FromUTF8(step_id)),
                            true);
    });
    graph_->SetExcludeHandler([this](const std::string &step_id, bool excluded) {
        engine_->set_step_excluded(step_id, excluded);
        graph_layout_dirty_ = true;
        RefreshAll();
        SetStatusBarMessage(wxString::Format(wxString::FromUTF8("%s %s."),
                                             excluded ? wxString::FromUTF8("Excluded")
                                                      : wxString::FromUTF8("Included"),
                                             wxString::FromUTF8(step_id)),
                            true);
    });
    graph_->SetBranchActivateHandler([this](int seq, const std::string &step_id) {
        /* Always keep selection/preview even when activate is refused (config). */
        PreviewStep(step_id);
        graph_->SetSelectedStep(step_id);
        if (engine_->activate_branch(seq, step_id)) {
            /* Preview first so RefreshAll / deferred OnEngineUpdate keep it. */
            graph_layout_dirty_ = true;
            RefreshAll();
            graph_->SetSelectedStep(step_id);
            PreviewStep(step_id);
            SetStatusBarMessage(wxString::Format(wxString::FromUTF8("Activated branch %s (seq %d)."),
                                                 wxString::FromUTF8(step_id), seq),
                                true);
        }
    });
    graph_->SetExecuteHandler([this](const std::string &step_id) {
        SetStatusBarMessage(wxString::Format(wxString::FromUTF8("Running %s…"),
                                             wxString::FromUTF8(step_id)));
        RunStepAction(step_id, true);
    });
    graph_->SetStatusHandler([this](const wxString &message) {
        SetStatusBarMessage(message, true);
    });
    graph_->SetShowExcludedNodes(engine_->options().show_excluded);
    graph_->SetShowIgnoredNodes(engine_->options().show_ignored);
    RefreshAll();
    UpdateWindowTitle();
    RelayoutMainPanes();
    Bind(wxEVT_SIZE, &MainFrame::OnFrameSize, this);
    StartStageWatcher();
    StartGlobalHotkeys();
    ensure_sop_incoming_dir(nullptr);
    if (engine_->options().batch) {
        batch_mode_ = true;
        if (GetMenuBar()) {
            GetMenuBar()->Check(ID_BATCH_MODE, true);
        }
        append_log(1, "batch mode enabled (-b/--batch)");
    }
    if (engine_->options().copy_title_only) {
        copy_title_only_ = true;
        if (GetMenuBar()) {
            GetMenuBar()->Check(ID_COPY_TITLE_ONLY, true);
        }
        append_log(1, "copy title only enabled (-t/--title)");
    }
    if (engine_->options().show_ignored) {
        append_log(1, "show ignored nodes on (-i/--show-ignored)");
    }
    if (!engine_->options().show_excluded) {
        append_log(1, "hide excluded nodes (-E/--hide-excluded)");
    }
}

MainFrame::~MainFrame() {
    global_hotkeys_.stop();
    if (stage_watcher_) {
        stage_watcher_->stop();
        stage_watcher_.reset();
    }
}

void MainFrame::UpdateWindowTitle() {
    SetTitle(wxString::Format(wxString::FromUTF8("sopwin — %s"),
                              wxString::FromUTF8(engine_->options().project_dir)));
}

void MainFrame::CreateMenu() {
    auto *menu_bar = new wxMenuBar();

    auto *file_menu = new wxMenu();
    AppendIconMenuItem(file_menu, ID_LOAD_SOP, wxString::FromUTF8("&Use...\tCtrl-U"), "file-import");
    AppendIconMenuItem(file_menu, ID_OPEN_PROJECT, wxString::FromUTF8("&Open...\tCtrl-O"), "folder-open");
    file_menu->AppendSeparator();
    AppendIconMenuItem(file_menu, ID_SAVE_PROJECT, wxString::FromUTF8("&Save\tCtrl-S"), "device-floppy");
    AppendIconMenuItem(file_menu, ID_REVERT_PROJECT, wxString::FromUTF8("&Revert"), "arrow-back-up");
    file_menu->AppendSeparator();
    AppendIconMenuItem(file_menu, wxID_EXIT, wxString::FromUTF8("E&xit\tCtrl-Q"), "logout");

    auto *procedure_menu = new wxMenu();
    AppendIconMenuItem(procedure_menu, ID_MAKE, wxString::FromUTF8("&Make\tF8"), "player-skip-forward");
    action_menu_item_ =
        AppendIconMenuItem(procedure_menu, ID_EXECUTE, wxString::FromUTF8("&Execute\tCtrl-Enter"),
                           "bolt");
    procedure_menu->AppendSeparator();
    AppendIconMenuItem(procedure_menu, ID_START_RESUME, wxString::FromUTF8("&Run\tF5"), "player-play");
    AppendIconMenuItem(procedure_menu, ID_PAUSE, wxString::FromUTF8("&Pause\tF9"), "player-pause");
    AppendIconMenuItem(procedure_menu, ID_STOP, wxString::FromUTF8("&Stop"), "player-stop");
    procedure_menu->AppendSeparator();
    AppendIconMenuItem(procedure_menu, ID_BACK, wxString::FromUTF8("&Back\tF7"), "player-skip-back");
    AppendIconMenuItem(procedure_menu, ID_RESET_PROCESS, wxString::FromUTF8("Reset to &origin"), "home");

    auto *options_menu = new wxMenu();
    options_menu->AppendCheckItem(ID_BATCH_MODE, wxString::FromUTF8("&Batch mode\tCtrl-B"));
    options_menu->Check(ID_BATCH_MODE, false);
    options_menu->AppendCheckItem(ID_COPY_TITLE_ONLY, wxString::FromUTF8("Copy &title only\tCtrl-T"));
    options_menu->Check(ID_COPY_TITLE_ONLY, false);

    view_menu_ = new wxMenu();
    AppendIconCheckItem(view_menu_, ID_SHOW_GRAPH, wxString::FromUTF8("Toggle &Graph\tF2"), "binary-tree");
    AppendIconCheckItem(view_menu_, ID_SHOW_LOG, wxString::FromUTF8("Toggle &Loggings\tCtrl-;"), "file-text");
    AppendIconCheckItem(view_menu_, ID_DESIGN_MODE, wxString::FromUTF8("&Design mode\tCtrl-D"), "pencil");
    AppendIconMenuItem(view_menu_, ID_REVEAL_HIDDEN, wxString::FromUTF8("&Reveal all hidden nodes\tCtrl-H"),
                       "eye");
    view_menu_->AppendSeparator();
    view_menu_->AppendCheckItem(ID_SHOW_EXCLUDED, wxString::FromUTF8("Show &excluded nodes\tCtrl-E"));
    view_menu_->AppendCheckItem(ID_SHOW_IGNORED, wxString::FromUTF8("Show &ignored nodes\tCtrl-I"));
    view_menu_->Check(ID_SHOW_GRAPH, true);
    view_menu_->Check(ID_DESIGN_MODE, false);
    view_menu_->Check(ID_SHOW_EXCLUDED, engine_->options().show_excluded);
    view_menu_->Check(ID_SHOW_IGNORED, engine_->options().show_ignored);

    config_menu_ = new wxMenu();

    auto *help_menu = new wxMenu();
    AppendIconMenuItem(help_menu, ID_HELP_SHORTCUTS, wxString::FromUTF8("&Keyboard Shortcuts\tF1"), "keyboard");
    AppendIconMenuItem(help_menu, ID_HELP_LEGENDS, wxString::FromUTF8("Le&gends"), "list-details");
    help_menu->AppendSeparator();
    AppendIconMenuItem(help_menu, ID_HELP_LICENSE, wxString::FromUTF8("&License"), "license");
    AppendIconMenuItem(help_menu, ID_HELP_ABOUT, wxString::FromUTF8("&About"), "info-circle");

    menu_bar->Append(file_menu, wxString::FromUTF8("&File"));
    menu_bar->Append(config_menu_, wxString::FromUTF8("&Config"));
    menu_bar->Append(procedure_menu, wxString::FromUTF8("&Procedure"));
    menu_bar->Append(options_menu, wxString::FromUTF8("&Options"));
    menu_bar->Append(view_menu_, wxString::FromUTF8("&View"));
    menu_bar->Append(help_menu, wxString::FromUTF8("&Help"));
    SetMenuBar(menu_bar);
    RebuildConfigMenu();

    Bind(wxEVT_MENU, &MainFrame::OnOpenProject, this, ID_OPEN_PROJECT);
    Bind(wxEVT_MENU, &MainFrame::OnSaveProject, this, ID_SAVE_PROJECT);
    Bind(wxEVT_MENU, &MainFrame::OnRevertProject, this, ID_REVERT_PROJECT);
    Bind(wxEVT_MENU, &MainFrame::OnLoadSop, this, ID_LOAD_SOP);
    Bind(wxEVT_MENU, &MainFrame::OnBack, this, ID_BACK);
    Bind(wxEVT_MENU, &MainFrame::OnMake, this, ID_MAKE);
    Bind(wxEVT_MENU, &MainFrame::OnBatchMode, this, ID_BATCH_MODE);
    Bind(wxEVT_MENU, &MainFrame::OnCopyTitleOnly, this, ID_COPY_TITLE_ONLY);
    Bind(wxEVT_MENU, &MainFrame::OnHotkeyBack, this, ID_HOTKEY_BACK);
    Bind(wxEVT_MENU, &MainFrame::OnHotkeyMake, this, ID_HOTKEY_MAKE);
    Bind(wxEVT_MENU, &MainFrame::OnHotkeyHome, this, ID_HOTKEY_HOME);
    Bind(wxEVT_MENU, &MainFrame::OnResetProcess, this, ID_RESET_PROCESS);
    Bind(wxEVT_MENU, &MainFrame::OnQuit, this, wxID_EXIT);
    Bind(wxEVT_MENU, &MainFrame::OnToggleGraph, this, ID_SHOW_GRAPH);
    Bind(wxEVT_MENU, &MainFrame::OnToggleLog, this, ID_SHOW_LOG);
    Bind(wxEVT_MENU, &MainFrame::OnToggleDesignMode, this, ID_DESIGN_MODE);
    Bind(wxEVT_MENU, &MainFrame::OnRevealHidden, this, ID_REVEAL_HIDDEN);
    Bind(wxEVT_MENU, &MainFrame::OnShowExcluded, this, ID_SHOW_EXCLUDED);
    Bind(wxEVT_MENU, &MainFrame::OnShowIgnored, this, ID_SHOW_IGNORED);
    Bind(wxEVT_MENU, &MainFrame::OnExecute, this, ID_EXECUTE);
    Bind(wxEVT_MENU, &MainFrame::OnCopy, this, ID_COPY);
    Bind(wxEVT_MENU, &MainFrame::OnStartResume, this, ID_START_RESUME);
    Bind(wxEVT_MENU, &MainFrame::OnPause, this, ID_PAUSE);
    Bind(wxEVT_MENU, &MainFrame::OnStop, this, ID_STOP);
    Bind(wxEVT_MENU, &MainFrame::OnHelpShortcuts, this, ID_HELP_SHORTCUTS);
    Bind(wxEVT_MENU, &MainFrame::OnHelpLegends, this, ID_HELP_LEGENDS);
    Bind(wxEVT_MENU, &MainFrame::OnHelpLicense, this, ID_HELP_LICENSE);
    Bind(wxEVT_MENU, &MainFrame::OnHelpAbout, this, ID_HELP_ABOUT);
    Bind(wxEVT_MENU, &MainFrame::OnVariant, this, ID_VARIANT_DEFAULT, ID_VARIANT_JA);
    Bind(wxEVT_MENU, &MainFrame::OnVariant, this, ID_VARIANT_SIMPLE);
    Bind(wxEVT_MENU, &MainFrame::OnConfigReset, this, ID_CONFIG_RESET);
    Bind(wxEVT_MENU, &MainFrame::OnConfigEnum, this, ID_CONFIG_ENUM_BASE,
         ID_CONFIG_ENUM_BASE + 32 * ID_CONFIG_ENUM_STRIDE - 1);
    Bind(wxEVT_MENU, &MainFrame::OnConfigEnumCycle, this, ID_CONFIG_ENUM_CYCLE_BASE,
         ID_CONFIG_ENUM_CYCLE_BASE + ID_CONFIG_ENUM_CYCLE_COUNT - 1);
    Bind(wxEVT_MENU, &MainFrame::OnConfigBit, this, ID_CONFIG_BIT_BASE, ID_CONFIG_BIT_BASE + 63);
}

void MainFrame::CreateAppToolBar() {
    toolbar_ = wxFrame::CreateToolBar(wxTB_TEXT | wxTB_HORIZONTAL | wxTB_FLAT);
    toolbar_->SetBackgroundColour(ios_card());
    toolbar_->AddTool(ID_LOAD_SOP, wxString::FromUTF8("Use..."), tabler_icon("file-import", wxSize(24, 24)),
                      wxString::FromUTF8("Open SOP suite / branch (Ctrl+U)"));
    toolbar_->AddTool(ID_OPEN_PROJECT, wxString::FromUTF8("Open..."), tabler_icon("folder-open", wxSize(24, 24)),
                      wxString::FromUTF8("Open project directory (Ctrl+O)"));
    toolbar_->AddSeparator();
    toolbar_->AddTool(ID_MAKE, wxString::FromUTF8("Make"), tabler_icon("player-skip-forward", wxSize(24, 24)),
                      wxString::FromUTF8("Run this step; on success go to the next (F8)"));
    toolbar_->AddTool(ID_EXECUTE, wxString::FromUTF8("Execute"), tabler_icon("bolt", wxSize(24, 24)),
                      wxString::FromUTF8("Run this step and stay here (Ctrl+Enter)"));
    toolbar_->AddSeparator();
    toolbar_->AddTool(ID_START_RESUME, wxString::FromUTF8("Run"), tabler_icon("player-play", wxSize(24, 24)),
                      wxString::FromUTF8("Auto-run continuously from the current step (F5)"));
    toolbar_->AddTool(ID_PAUSE, wxString::FromUTF8("Pause"), tabler_icon("player-pause", wxSize(24, 24)),
                      wxString::FromUTF8("Request pause after the current in-flight step (F9)"));
    toolbar_->AddTool(ID_STOP, wxString::FromUTF8("Stop"), tabler_icon("player-stop", wxSize(24, 24)),
                      wxString::FromUTF8("Forcibly interrupt the currently running step"));
    toolbar_->AddSeparator();
    toolbar_->AddTool(wxID_EXIT, wxString::FromUTF8("Exit"), tabler_icon("logout", wxSize(24, 24)),
                      wxString::FromUTF8("Exit the program (Ctrl+Q)"));
    toolbar_->Realize();
    Bind(wxEVT_TOOL, &MainFrame::OnLoadSop, this, ID_LOAD_SOP);
    Bind(wxEVT_TOOL, &MainFrame::OnOpenProject, this, ID_OPEN_PROJECT);
    Bind(wxEVT_TOOL, &MainFrame::OnMake, this, ID_MAKE);
    Bind(wxEVT_TOOL, &MainFrame::OnExecute, this, ID_EXECUTE);
    Bind(wxEVT_TOOL, &MainFrame::OnCopy, this, ID_COPY);
    Bind(wxEVT_TOOL, &MainFrame::OnStartResume, this, ID_START_RESUME);
    Bind(wxEVT_TOOL, &MainFrame::OnPause, this, ID_PAUSE);
    Bind(wxEVT_TOOL, &MainFrame::OnStop, this, ID_STOP);
    Bind(wxEVT_TOOL, &MainFrame::OnQuit, this, wxID_EXIT);
}

void MainFrame::SetupAccelerators() {
    /* Nearly all shortcuts live on menu items (\t…). Duplicating them in the
     * accelerator table fires handlers twice — Batch F8 Make was copying then
     * immediately advancing again so the clipboard step looked broken.
     * Ctrl+Enter is menu-bound too; keep table empty unless a non-menu accel
     * is required later. */
    SetAcceleratorTable(wxNullAcceleratorTable);
}

void MainFrame::StartGlobalHotkeys() {
    const bool ok = global_hotkeys_.start(
        [this]() {
            wxCommandEvent ev(wxEVT_MENU, ID_HOTKEY_BACK);
            AddPendingEvent(ev);
        },
        [this]() {
            wxCommandEvent ev(wxEVT_MENU, ID_HOTKEY_MAKE);
            AddPendingEvent(ev);
        },
        [this]() {
            wxCommandEvent ev(wxEVT_MENU, ID_HOTKEY_HOME);
            AddPendingEvent(ev);
        });
    if (ok) {
        append_log(1, "global hotkeys: Super+Shift+F7 Back, F8 Make, Home reset origin");
    } else {
        append_log(0, "global hotkeys unavailable (X11 grab failed)");
    }
}

wxPanel *MainFrame::MakeCard(wxWindow *parent) {
    auto *card = new wxPanel(parent);
    card->SetBackgroundColour(ios_card());
    return card;
}

void MainFrame::CreateUi() {
    content_panel_ = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                 wxTAB_TRAVERSAL | wxCLIP_CHILDREN);
    content_panel_->SetBackgroundColour(ios_bg());

    auto *root = new wxBoxSizer(wxVERTICAL);

    splitter_ = new wxSplitterWindow(content_panel_, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                     wxSP_LIVE_UPDATE | wxSP_3D);
    splitter_->SetMinimumPaneSize(80);
    splitter_->SetSashGravity(0.0); /* keep graph height when the frame grows/shrinks */
    splitter_->Bind(wxEVT_SPLITTER_SASH_POS_CHANGING, &MainFrame::OnGraphSashChanging, this);
    splitter_->Bind(wxEVT_SPLITTER_SASH_POS_CHANGED, &MainFrame::OnGraphSashChanged, this);

    graph_pane_ = new wxPanel(splitter_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL | wxCLIP_CHILDREN);
    graph_pane_->SetBackgroundColour(ios_bg());
    auto *graph_sizer = new wxBoxSizer(wxVERTICAL);
    graph_sizer->Add(MakePaneHeader(graph_pane_, &graph_detach_btn_,
                                    [this]() { ToggleGraphDetach(); }),
                     0, wxEXPAND);
    graph_ = new SopGraphCanvas(graph_pane_, engine_);
    graph_sizer->Add(graph_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    graph_pane_->SetSizer(graph_sizer);

    main_pane_ = new wxPanel(splitter_);
    main_pane_->SetBackgroundColour(ios_bg());
    auto *main_sizer = new wxBoxSizer(wxVERTICAL);

    work_splitter_ = new wxSplitterWindow(main_pane_, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                          wxSP_LIVE_UPDATE | wxSP_3D);
    work_splitter_->SetMinimumPaneSize(120);
    work_splitter_->SetSashGravity(1.0); /* keep log width when resizing */

    detail_pane_ = new wxPanel(work_splitter_);
    detail_pane_->SetBackgroundColour(ios_bg());
    auto *detail_sizer = new wxBoxSizer(wxVERTICAL);

    auto *progress_row = new wxBoxSizer(wxHORIZONTAL);
    progress_gauge_ = new wxGauge(detail_pane_, wxID_ANY, 100, wxDefaultPosition, wxSize(-1, 10));
    progress_gauge_->SetValue(0);
    progress_gauge_->SetBackgroundColour(ios_bg());
    progress_label_ = new wxStaticText(detail_pane_, wxID_ANY, wxString::FromUTF8("0 / 0"));
    progress_label_->SetForegroundColour(ios_muted());
    progress_row->Add(progress_gauge_, 1, wxEXPAND | wxRIGHT, 10);
    progress_row->Add(progress_label_, 0, wxALIGN_CENTER_VERTICAL);
    detail_sizer->Add(progress_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    auto *header = MakeCard(detail_pane_);
    auto *header_sizer = new wxBoxSizer(wxHORIZONTAL);
    role_icon_ = new wxStaticBitmap(header, wxID_ANY, role_icon(SopStep{}, wxSize(28, 28)));
    role_label_ = new wxStaticText(header, wxID_ANY, wxString::FromUTF8("Role"));
    title_label_ = new wxStaticText(header, wxID_ANY, wxString::FromUTF8("Title"));
    desc_label_ = new wxStaticText(header, wxID_ANY, wxString::FromUTF8(""));
    status_label_ = new wxStaticText(header, wxID_ANY, wxString::FromUTF8("Pending"));
    wxFont title_font = title_label_->GetFont();
    title_font.SetPointSize(title_font.GetPointSize() + 4);
    title_font.MakeBold();
    title_label_->SetFont(title_font);
    wxFont role_font = role_label_->GetFont();
    role_font.MakeBold();
    role_label_->SetFont(role_font);
    desc_label_->SetForegroundColour(ios_muted());
    header_sizer->Add(role_icon_, 0, wxALIGN_CENTER_VERTICAL | wxALL, 14);
    auto *text_col = new wxBoxSizer(wxVERTICAL);
    text_col->Add(role_label_, 0, wxTOP | wxRIGHT, 8);
    text_col->Add(title_label_, 0, wxRIGHT, 8);
    text_col->Add(desc_label_, 0, wxRIGHT | wxBOTTOM, 8);
    header_sizer->Add(text_col, 1, wxEXPAND);
    header_sizer->Add(status_label_, 0, wxALIGN_CENTER_VERTICAL | wxALL, 14);
    header->SetSizer(header_sizer);
    detail_sizer->Add(header, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    auto *content = MakeCard(detail_pane_);
    auto *content_sizer = new wxBoxSizer(wxVERTICAL);
    body_view_ = new wxTextCtrl(content, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxBORDER_NONE);
    body_view_->SetBackgroundColour(ios_card());
    wxFont mono = body_view_->GetFont();
    mono.SetFamily(wxFONTFAMILY_TELETYPE);
    body_view_->SetFont(mono);
    content_sizer->Add(body_view_, 1, wxEXPAND | wxALL, 12);

    content->SetSizer(content_sizer);
    detail_sizer->Add(content, 1, wxEXPAND | wxALL, 12);
    detail_pane_->SetSizer(detail_sizer);

    log_host_ = new wxPanel(work_splitter_);
    log_host_->SetBackgroundColour(ios_bg());
    log_host_sizer_ = new wxBoxSizer(wxVERTICAL);
    log_host_sizer_->Add(MakePaneHeader(log_host_, &log_detach_btn_, [this]() { ToggleLogDetach(); }), 0,
                         wxEXPAND);
    log_view_ = new SopLogView(log_host_);
    log_view_->SetAttachHandler([this]() { ReattachLogPane(); });
    log_host_sizer_->Add(log_view_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
    log_host_->SetSizer(log_host_sizer_);
    log_host_->Hide();

    /* Start unsplit — detail fills; log opens as the right pane on demand. */
    work_splitter_->Initialize(detail_pane_);
    main_sizer->Add(work_splitter_, 1, wxEXPAND);
    main_pane_->SetSizer(main_sizer);
    splitter_->SplitHorizontally(graph_pane_, main_pane_, graph_split_sash_);
    root->Add(splitter_, 1, wxEXPAND | wxALL, 8);
    content_panel_->SetSizer(root);
}


wxFrame *create_main_frame(SopEngine *engine) {
    return new MainFrame(engine);
}

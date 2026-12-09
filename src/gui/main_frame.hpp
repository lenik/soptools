#ifndef GUI_MAIN_FRAME_HPP
#define GUI_MAIN_FRAME_HPP

#include "engine/engine.hpp"
#include "engine/stage_watcher.hpp"
#include "gui/global_hotkeys.hpp"
#include "gui/graph_canvas.hpp"
#include "gui/log_view.hpp"
#include "gui/suite_status_bar.hpp"

#include <wx/bmpbuttn.h>
#include <wx/frame.h>
#include <wx/gauge.h>
#include <wx/menu.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/timer.h>

class wxSplitterEvent;
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/toolbar.h>

#include <memory>
#include <set>
#include <string>

class MainFrame : public wxFrame {
public:
    explicit MainFrame(SopEngine *engine);
    ~MainFrame() override;
    void UpdateWindowTitle();

private:
    SopEngine *engine_;
    SopGraphCanvas *graph_ = nullptr;
    wxPanel *graph_pane_ = nullptr;
    wxPanel *main_pane_ = nullptr; /* work area under graph (detail | log) */
    wxPanel *detail_pane_ = nullptr; /* progress + step header + body */
    wxFrame *graph_detached_frame_ = nullptr;
    wxBitmapButton *graph_detach_btn_ = nullptr;
    wxBitmapButton *log_detach_btn_ = nullptr;
    /* 0 = not chosen yet → first layout uses 1:1 (half client height). */
    int graph_split_sash_ = 0;
    bool ignore_graph_sash_event_ = false; /* skip remembering programmatic sash sets */
    int log_split_sash_ = -280; /* negative = width from right when first shown */
    wxGauge *progress_gauge_ = nullptr;
    wxStaticText *progress_label_ = nullptr;
    wxStaticBitmap *role_icon_ = nullptr;
    wxStaticText *role_label_ = nullptr;
    wxStaticText *title_label_ = nullptr;
    wxStaticText *desc_label_ = nullptr;
    wxStaticText *status_label_ = nullptr;
    wxTextCtrl *body_view_ = nullptr;
    SopLogView *log_view_ = nullptr;
    wxPanel *log_host_ = nullptr;
    wxBoxSizer *log_host_sizer_ = nullptr;
    wxSplitterWindow *splitter_ = nullptr; /* graph | main */
    wxSplitterWindow *work_splitter_ = nullptr; /* detail | log (right pane) */
    wxPanel *content_panel_ = nullptr;
    wxToolBar *toolbar_ = nullptr;
    wxMenu *view_menu_ = nullptr;
    wxMenu *variant_menu_ = nullptr;
    wxMenu *config_menu_ = nullptr;
    wxMenuItem *action_menu_item_ = nullptr;
    std::vector<std::string> config_enum_names_;
    std::vector<std::string> config_bit_names_;
    bool show_log_ = false;
    bool show_graph_ = true;
    bool design_mode_ = false;
    bool graph_layout_dirty_ = true;
    bool preview_mode_ = false;
    std::string preview_step_id_;
    std::string last_current_step_id_;
    wxString sticky_status_;
    wxTimer sticky_status_timer_;
    static constexpr int kStickyStatusMs = 12000;
    std::unique_ptr<SopStageWatcher> stage_watcher_;
    bool agent_busy_ = false;
    std::string agent_step_id_;
    bool batch_mode_ = false;
    /* Clipboard gets step display title instead of full prompt body. */
    bool copy_title_only_ = false;
    /* Chat/paste steps that advanced after clipboard copy; claim incoming later. */
    std::set<std::string> batch_pending_paste_ids_;
    /* Dedupe batch toasts when auto-run pauses on the same step. */
    SopAutoRunState last_auto_run_state_ = SopAutoRunState::Idle;
    std::string last_auto_run_toast_sid_;
    /* Shell ids observed running — used to toast on completion. */
    std::set<std::string> shell_running_ids_;
    SopGlobalHotkeys global_hotkeys_;

    void CreateMenu();
    void CreateAppToolBar();
    void SetupAccelerators();
    void StartGlobalHotkeys();
    wxPanel *MakeCard(wxWindow *parent);
    void CreateUi();
    wxRect ContentAreaRect() const;
    void RelayoutMainPanes();
    void OnFrameSize(wxSizeEvent &evt);
    void append_log(int level, const std::string &msg);
    void SetStatusBarMessage(const wxString &text, bool sticky = false);
    void ClearStickyStatus();
    void OnStickyStatusTimeout(wxTimerEvent &);
    void RefreshSuiteBadge();
    SuiteStatusBar *SuiteBar();
    void SetAgentBusy(bool busy);
    bool QuietBatchActive() const;
    void NotifyUser(const wxString &title, const wxString &message);
    /* Batch toast: title = step id + display title; body = "Action: what happened". */
    void NotifyBatchStep(const SopStep *step, const wxString &action, const wxString &happened);
    /* Execution-result toast: "Copied: <title>" / "Succeeded to run: <title>". */
    void NotifyStepResult(const wxString &verb, const SopStep *step);
    bool ResolveStepInteractions(const SopStep &step, std::string *resolved_body);
    /* Work helpers return status text; GUI (DoMake/…) builds toasts. */
    struct GuiNote {
        bool ok = false;
        wxString message;
    };
    GuiNote RunAgentFlow(const SopStep &step);
    GuiNote RunAgentFlowBatch(const SopStep &step, const std::string &prompt);
    /* Claim stagedir/Save-As/incoming for a paste step. ok+msg = done; !ok+empty = skip. */
    GuiNote TryFinishBatchPasteStep(const SopStep &step);
    /* On next Make: finish pending pastes if input exists; otherwise skip. */
    void FlushPendingBatchPastes();
    bool CopyStepPrompt(const SopStep &step, wxString *err = nullptr);
    /* If current step is an incomplete chat .get, run agent. */
    bool MaybeOpenChatAgentForCurrent();
    void RunStepAction(const std::string &step_id, bool force);
    void DoExecute(bool force);
    void DoCopy();
    void DoBack(bool from_hotkey);
    void DoMake(bool from_hotkey);
    /* Batch: toast when auto-run pauses / finishes (engine only logs). */
    void NotifyAutoRunGuiState();
    /* Toast Succeeded/Failed to run when a shell exits (batch). */
    void NotifyShellCompletions();
    /* Drop graph-click preview, select + scroll the run location into view. */
    void FollowCurrentStep(bool force_scroll);
    void RefreshProgressBar();
    void PreviewStep(const std::string &step_id);
    void PreviewJoin(const SopGraphJoin &join);
    void RefreshStepView();
    void RefreshStatusBar();
    void RefreshActionTool();
    void RefreshRunTools();
    void RefreshNav();
    void SyncVariantMenu();
    void RebuildConfigMenu();
    void SyncConfigMenu();
    std::string ConfigLabelLocale() const;
    void SwitchVariant(const std::string &variant);
    void SetGraphVisible(bool visible);
    void SetLoggingVisible(bool visible);
    void SetDesignMode(bool enabled);
    void RevealAllHiddenNodes();
    void ToggleGraphDetach();
    void DetachGraphPane();
    void AttachGraphPane();
    void DetachLogPane();
    void ReattachLogPane();
    void ToggleLogDetach();
    void RefreshAll();
    void StartStageWatcher();
    void OnStageDirChanged();
    /* Claim expected stage files; prompt if leftovers remain. false = block advance.
     * Fills *note for the GUI toast layer (no notify here). */
    bool DrainStageOrPromptExtras(const SopStep *step, wxString *note = nullptr);
    void OnBack(wxCommandEvent &);
    void OnMake(wxCommandEvent &);
    void OnBatchMode(wxCommandEvent &);
    void OnCopyTitleOnly(wxCommandEvent &);
    void OnHotkeyBack(wxCommandEvent &);
    void OnHotkeyMake(wxCommandEvent &);
    void OnHotkeyHome(wxCommandEvent &);
    void OnResetProcess(wxCommandEvent &);
    void DoResetProcess(bool from_hotkey);
    void OnExecute(wxCommandEvent &);
    void OnCopy(wxCommandEvent &);
    void OnStartResume(wxCommandEvent &);
    void OnPause(wxCommandEvent &);
    void OnStop(wxCommandEvent &);
    void OnGraphDetachedClose(wxCloseEvent &evt);
    void OnToggleGraph(wxCommandEvent &);
    void OnToggleLog(wxCommandEvent &);
    void OnToggleDesignMode(wxCommandEvent &);
    void OnRevealHidden(wxCommandEvent &);
    void OnShowExcluded(wxCommandEvent &);
    void OnShowIgnored(wxCommandEvent &);
    void OnGraphSashChanging(wxSplitterEvent &evt);
    void OnGraphSashChanged(wxSplitterEvent &evt);
    void OnEngineUpdate();
    void OnQuit(wxCommandEvent &);
    void OnOpenProject(wxCommandEvent &);
    void OnSaveProject(wxCommandEvent &);
    void OnRevertProject(wxCommandEvent &);
    void OnLoadSop(wxCommandEvent &);
    void OnHelpShortcuts(wxCommandEvent &);
    void OnHelpLegends(wxCommandEvent &);
    void OnHelpLicense(wxCommandEvent &);
    void OnHelpAbout(wxCommandEvent &);
    void OnVariant(wxCommandEvent &);
    void OnConfigEnum(wxCommandEvent &);
    void OnConfigEnumCycle(wxCommandEvent &);
    void OnConfigBit(wxCommandEvent &);
    void OnConfigReset(wxCommandEvent &);
};

wxFrame *create_main_frame(SopEngine *engine);

#endif /* GUI_MAIN_FRAME_HPP */

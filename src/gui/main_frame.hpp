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

class wxSplitterEvent;
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/toolbar.h>

#include <memory>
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
    int graph_split_sash_ = 220;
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
    wxMenu *lang_menu_ = nullptr;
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
    size_t sticky_status_index_ = static_cast<size_t>(-1);
    std::unique_ptr<SopStageWatcher> stage_watcher_;
    bool agent_busy_ = false;
    std::string agent_step_id_;
    bool batch_mode_ = false;
    /* One-shot quiet Make from global hotkey (even if menu Batch mode is off). */
    bool force_batch_once_ = false;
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
    void RefreshSuiteBadge();
    SuiteStatusBar *SuiteBar();
    void SetAgentBusy(bool busy);
    bool QuietBatchActive() const;
    void NotifyUser(const wxString &title, const wxString &message);
    bool ResolveStepInteractions(const SopStep &step, std::string *resolved_body);
    bool RunAgentFlow(const SopStep &step);
    bool RunAgentFlowBatch(const SopStep &step, const std::string &prompt);
    bool CopyStepPrompt(const SopStep &step, wxString *err = nullptr);
    /* If current step is an incomplete chat .get, run agent. */
    bool MaybeOpenChatAgentForCurrent();
    void RunStepAction(const std::string &step_id, bool force);
    void DoExecute(bool force);
    void DoCopy();
    void DoBack(bool from_hotkey);
    void DoMake(bool from_hotkey);
    void RefreshProgressBar();
    void PreviewStep(const std::string &step_id);
    void PreviewJoin(const SopGraphJoin &join);
    void RefreshStepView();
    void RefreshStatusBar();
    void RefreshActionTool();
    void RefreshRunTools();
    void RefreshNav();
    void SyncLanguageMenu();
    void RebuildConfigMenu();
    void SyncConfigMenu();
    std::string ConfigLabelLocale() const;
    void SwitchLanguagePack(const std::string &lang);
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
    /* Claim expected stage files; prompt if leftovers remain. false = block advance. */
    bool DrainStageOrPromptExtras(const SopStep *step);
    void OnBack(wxCommandEvent &);
    void OnMake(wxCommandEvent &);
    void OnBatchMode(wxCommandEvent &);
    void OnHotkeyBack(wxCommandEvent &);
    void OnHotkeyMake(wxCommandEvent &);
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
    void OnGraphSashChanging(wxSplitterEvent &evt);
    void OnGraphSashChanged(wxSplitterEvent &evt);
    void OnEngineUpdate();
    void OnQuit(wxCommandEvent &);
    void OnOpenProject(wxCommandEvent &);
    void OnSaveProject(wxCommandEvent &);
    void OnRevertProject(wxCommandEvent &);
    void OnLoadSop(wxCommandEvent &);
    void OnHelpShortcuts(wxCommandEvent &);
    void OnHelpLicense(wxCommandEvent &);
    void OnHelpAbout(wxCommandEvent &);
    void OnLanguagePack(wxCommandEvent &);
    void OnConfigEnum(wxCommandEvent &);
    void OnConfigBit(wxCommandEvent &);
    void OnConfigReset(wxCommandEvent &);
};

wxFrame *create_main_frame(SopEngine *engine);

#endif /* GUI_MAIN_FRAME_HPP */

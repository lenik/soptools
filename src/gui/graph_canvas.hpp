#ifndef GUI_GRAPH_CANVAS_HPP
#define GUI_GRAPH_CANVAS_HPP

#include "engine/engine.hpp"
#include "graph/graph_model.hpp"

#include <wx/panel.h>
#include <wx/timer.h>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

class wxGraphicsContext;
class wxMenu;

/* Compatibility aliases for paint/style. */
using SopGraphNode = sopgraph::StepNode;
using SopGraphJoin = sopgraph::JoinNode;
using SopGraphEdge = sopgraph::GraphEdge;
using SopJoinKind = sopgraph::JoinKind;

class SopGraphCanvas : public wxPanel {
public:
    using StepSelectFn = std::function<void(const std::string &step_id)>;
    using StepMoveFn = std::function<void(const std::string &step_id, size_t path_index)>;
    using StepActionFn = std::function<void(const std::string &step_id)>;
    using BranchActivateFn = std::function<void(int seq, const std::string &step_id)>;
    using JoinSelectFn = std::function<void(const SopGraphJoin &join)>;
    using StatusFn = std::function<void(const wxString &message)>;

    SopGraphCanvas(wxWindow *parent, SopEngine *engine);

    void Rebuild();
    void RedrawGraph();
    void SyncNodeStates();
    void SetCurrentIndex(size_t index);
    void ScrollToCurrentNode(bool animated = true);
    /* force: recenter even if the node already looks on-screen. */
    void ScrollToStepId(const std::string &step_id, bool animated = true, bool force = false);
    bool IsNodeInViewport(const SopGraphNode &node) const;
    void SetSelectedStep(const std::string &step_id);
    void SetDesignMode(bool enabled);
    bool IsDesignMode() const { return design_mode_; }
    void RevealAllHidden();
    bool HasHiddenSteps() const { return !hidden_step_ids_.empty(); }
    /* View filters: excluded = unchosen Select option; ignored = Require-* fail. */
    void SetShowExcludedNodes(bool show);
    void SetShowIgnoredNodes(bool show);
    bool ShowExcludedNodes() const { return show_excluded_; }
    bool ShowIgnoredNodes() const { return show_ignored_; }
    bool ShouldShowStep(const std::string &step_id) const;
    void SetStepSelectHandler(StepSelectFn fn) { step_select_ = std::move(fn); }
    void SetMoveToHandler(StepMoveFn fn) { move_to_fn_ = std::move(fn); }
    void SetExecuteHandler(StepActionFn fn) { execute_fn_ = std::move(fn); }
    void SetExcludeHandler(std::function<void(const std::string &, bool)> fn) { exclude_fn_ = std::move(fn); }
    void SetBranchActivateHandler(BranchActivateFn fn) { branch_activate_fn_ = std::move(fn); }
    void SetJoinSelectHandler(JoinSelectFn fn) { join_select_ = std::move(fn); }
    void SetStatusHandler(StatusFn fn) { status_fn_ = std::move(fn); }

private:
    wxDECLARE_EVENT_TABLE();

    static constexpr int ID_REDRAW = wxID_HIGHEST + 50;
    static constexpr int ID_CTX_EXCLUDED = wxID_HIGHEST + 51;
    static constexpr int ID_CTX_EXECUTE = wxID_HIGHEST + 52;
    static constexpr int ID_CTX_MOVE_HERE = wxID_HIGHEST + 53;

    SopEngine *engine_;
    sopgraph::GraphModel model_;
    /* Index caches into model_ (steps in layout order; joins). */
    std::vector<SopGraphNode *> steps_;
    std::vector<SopGraphJoin *> joins_;

    wxSize graph_size_{800, 160};
    /* Content bbox origin in graph space (may be < 0 after design drag). */
    wxPoint content_min_{0, 0};
    double zoom_ = 1.0;
    double default_zoom_ = 1.0;
    wxPoint pan_{0, 0};
    bool panning_ = false;
    bool user_panned_ = false;
    wxPoint pan_start_;
    wxPoint pan_origin_;
    int cols_per_row_ = 6;
    int hover_node_ = -1;
    int hover_join_ = -1;
    int tab_focus_node_ = -1;
    int drag_node_ = -1;
    int drag_join_ = -1;
    wxPoint drag_grab_{0, 0};
    bool design_mode_ = false;
    bool show_excluded_ = true;  /* unchosen Select options (default shown) */
    bool show_ignored_ = false;  /* Require-* not met (default hidden) */
    std::map<std::string, wxPoint> design_pos_;
    std::set<std::string> hidden_step_ids_;
    std::string selected_step_id_;
    std::string selected_join_id_;
    std::string context_step_id_;
    StepSelectFn step_select_;
    StepMoveFn move_to_fn_;
    StepActionFn execute_fn_;
    std::function<void(const std::string &, bool)> exclude_fn_;
    BranchActivateFn branch_activate_fn_;
    JoinSelectFn join_select_;
    StatusFn status_fn_;
    wxTimer pan_anim_timer_;
    wxPoint pan_anim_start_{0, 0};
    wxPoint pan_anim_target_{0, 0};
    int pan_anim_step_ = 0;
    int layout_cols_key_ = 0;
    static constexpr int kPanAnimSteps = 16;

    void LayoutGraph();
    void FinalizeGraphTopology();
    void RefreshNodeCaches();
    void RewireEdges();
    void ApplyDesignPositions();
    void RememberDesignPositions();
    void ToggleSelectedPlaceholder();
    void SelectJoin(int join_index);
    wxString JoinKindLabel(SopJoinKind kind) const;
    void CenterPan();
    wxPoint PanToShowNode(const SopGraphNode &node, bool center_in_view = false) const;
    wxPoint PanToShowNodes(const std::vector<const SopGraphNode *> &nodes, wxPoint pan) const;
    wxPoint PanToCenterNodes(const std::vector<const SopGraphNode *> &nodes) const;
    wxPoint ClampPanPoint(wxPoint pan) const;
    wxPoint FillHorizontalPan(wxPoint pan) const;
    bool IsNodeInViewport(const SopGraphNode &node, wxPoint pan) const;
    bool AreNodesInViewport(const std::vector<const SopGraphNode *> &nodes) const;
    bool AreNodesInViewport(const std::vector<const SopGraphNode *> &nodes, wxPoint pan) const;
    std::vector<const SopGraphNode *> CollectFocusNodes(const std::string &step_id) const;
    std::vector<const SopGraphNode *> CollectVisibleNodes(wxPoint pan) const;
    void StartPanAnimation(const wxPoint &target);
    void FinishPanAnimation();
    void ReportStatus(const wxString &message);
    int LayoutColumnsPerRow() const;
    int MaxColumnsThatFit() const;
    wxPoint ScreenToGraph(const wxPoint &screen) const;
    int HitTestNode(const wxPoint &graph_pt) const;
    /* Returns node index when graph_pt is on that node's state icon, else -1. */
    int HitTestNodeStateIcon(const wxPoint &graph_pt) const;
    int HitTestJoin(const wxPoint &graph_pt) const;
    void ShowNodeContextMenu(const wxPoint &screen_pos, const std::string &step_id);
    wxRect NodeScreenRect(const SopGraphNode &node) const;
    wxRect JoinScreenRect(const SopGraphJoin &join) const;
    void UpdateHover(int node_index);
    void UpdateJoinHover(int join_index);
    void UpdateGraphExtents();

    void OnPaint(wxPaintEvent &);
    void OnSize(wxSizeEvent &);
    void OnMouseWheel(wxMouseEvent &);
    void OnMouseDown(wxMouseEvent &);
    void OnMouseDClick(wxMouseEvent &);
    void OnMouseUp(wxMouseEvent &);
    void OnMouseMove(wxMouseEvent &);
    void OnMouseLeave(wxMouseEvent &);
    void OnMouseEnter(wxMouseEvent &);
    void OnKeyDown(wxKeyEvent &);
    void OnContextMenu(wxContextMenuEvent &);
    void OnRedraw(wxCommandEvent &);
    void OnCtxExcluded(wxCommandEvent &);
    void OnCtxExecute(wxCommandEvent &);
    void OnCtxMoveHere(wxCommandEvent &);
    void OnPanAnimTimer(wxTimerEvent &);
    void DrawNode(wxGraphicsContext *gc, const SopGraphNode &node);
    void DrawJoin(wxGraphicsContext *gc, const SopGraphJoin &join) const;
    void DrawEdge(wxGraphicsContext *gc, const SopGraphEdge &edge) const;
    void RelayoutIfNeeded();
    int LayoutColumnsKey() const;
    void ClampPan();
    void MoveLocationToNode(int node_index);
};

#endif /* GUI_GRAPH_CANVAS_HPP */

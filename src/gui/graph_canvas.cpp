/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/graph_canvas.hpp"
#include "gui/graph_style.hpp"
#include "model/step_interact.hpp"

#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>
#include <wx/menu.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <vector>

#include "gui/graph_canvas_layout.hpp"
#include "gui/theme.hpp"

namespace {

wxMenuItem *AppendMenuItem(wxMenu *menu, int id, const wxString &label, const char *tabler) {
    return AppendIconMenuItem(menu, id, label, tabler);
}

wxMenuItem *AppendCheckMenuItem(wxMenu *menu, int id, const wxString &label, const char * /*tabler*/) {
    /* GTK rejects SetBitmap on wxITEM_CHECK (not an image menu item). */
    return menu->AppendCheckItem(id, label);
}

} /* namespace */

wxBEGIN_EVENT_TABLE(SopGraphCanvas, wxPanel)
    EVT_PAINT(SopGraphCanvas::OnPaint)
    EVT_SIZE(SopGraphCanvas::OnSize)
    EVT_MOUSEWHEEL(SopGraphCanvas::OnMouseWheel)
    EVT_LEFT_DOWN(SopGraphCanvas::OnMouseDown)
    EVT_LEFT_DCLICK(SopGraphCanvas::OnMouseDClick)
    EVT_LEFT_UP(SopGraphCanvas::OnMouseUp)
    EVT_MOTION(SopGraphCanvas::OnMouseMove)
    EVT_LEAVE_WINDOW(SopGraphCanvas::OnMouseLeave)
    EVT_ENTER_WINDOW(SopGraphCanvas::OnMouseEnter)
    EVT_KEY_DOWN(SopGraphCanvas::OnKeyDown)
    EVT_CONTEXT_MENU(SopGraphCanvas::OnContextMenu)
    EVT_MENU(SopGraphCanvas::ID_REDRAW, SopGraphCanvas::OnRedraw)
    EVT_MENU(SopGraphCanvas::ID_CTX_EXCLUDED, SopGraphCanvas::OnCtxExcluded)
    EVT_MENU(SopGraphCanvas::ID_CTX_EXECUTE, SopGraphCanvas::OnCtxExecute)
    EVT_MENU(SopGraphCanvas::ID_CTX_MOVE_HERE, SopGraphCanvas::OnCtxMoveHere)
wxEND_EVENT_TABLE()

SopGraphCanvas::SopGraphCanvas(wxWindow *parent, SopEngine *engine)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(-1, 200), wxBORDER_SIMPLE | wxCLIP_CHILDREN),
      engine_(engine),
      pan_anim_timer_(this) {
    SetBackgroundColour(SopGraphBgColour());
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    SetDoubleBuffered(true);
    SetMinSize(wxSize(-1, 120));
    SetFocus();
    pan_anim_timer_.Bind(wxEVT_TIMER, &SopGraphCanvas::OnPanAnimTimer, this);
    RedrawGraph();
}

void SopGraphCanvas::SetCurrentIndex(size_t index) {
    for (auto *n : steps_) {
        n->is_current = n->on_active_path && n->path_index == index;
        n->selected = n->step_id == selected_step_id_;
    }
    Refresh(false);
}

wxPoint SopGraphCanvas::PanToShowNode(const SopGraphNode &node, bool center_in_view) const {
    std::vector<const SopGraphNode *> nodes{&node};
    if (center_in_view) {
        return PanToCenterNodes(nodes);
    }
    return PanToShowNodes(nodes, pan_);
}

wxPoint SopGraphCanvas::PanToShowNodes(const std::vector<const SopGraphNode *> &nodes, wxPoint pan) const {
    const wxSize client = GetClientSize();
    if (client.x <= 0 || client.y <= 0 || nodes.empty()) {
        return pan;
    }
    const int margin = 32;
    for (const SopGraphNode *node : nodes) {
        if (!node) {
            continue;
        }
        const int left = pan.x + static_cast<int>(node->pos.x * zoom_);
        const int top = pan.y + static_cast<int>(node->pos.y * zoom_);
        const int right = left + static_cast<int>(node->size.x * zoom_);
        const int bottom = top + static_cast<int>(node->size.y * zoom_);
        if (left < margin) {
            pan.x += margin - left;
        } else if (right > client.x - margin) {
            pan.x -= right - (client.x - margin);
        }
        if (top < margin) {
            pan.y += margin - top;
        } else if (bottom > client.y - margin) {
            pan.y -= bottom - (client.y - margin);
        }
    }
    return pan;
}

wxPoint SopGraphCanvas::PanToCenterNodes(const std::vector<const SopGraphNode *> &nodes) const {
    const wxSize client = GetClientSize();
    if (client.x <= 0 || client.y <= 0 || nodes.empty()) {
        return pan_;
    }
    int min_x = std::numeric_limits<int>::max();
    int min_y = std::numeric_limits<int>::max();
    int max_x = std::numeric_limits<int>::min();
    int max_y = std::numeric_limits<int>::min();
    for (const SopGraphNode *node : nodes) {
        if (!node) {
            continue;
        }
        min_x = std::min(min_x, node->pos.x);
        min_y = std::min(min_y, node->pos.y);
        max_x = std::max(max_x, node->pos.x + node->size.x);
        max_y = std::max(max_y, node->pos.y + node->size.y);
    }
    if (min_x > max_x || min_y > max_y) {
        return pan_;
    }
    const double cx = (static_cast<double>(min_x) + static_cast<double>(max_x)) / 2.0;
    const double cy = (static_cast<double>(min_y) + static_cast<double>(max_y)) / 2.0;
    return wxPoint(client.x / 2 - static_cast<int>(cx * zoom_),
                   client.y / 2 - static_cast<int>(cy * zoom_));
}

wxPoint SopGraphCanvas::ClampPanPoint(wxPoint pan) const {
    const wxSize client = GetClientSize();
    if (client.x < 1 || client.y < 1) {
        return pan;
    }
    const int margin = 8;
    /* Content may extend above/left of (0,0) after design drag — clamp against
     * the real bbox so panning can still reveal those nodes. */
    const int left = static_cast<int>(content_min_.x * zoom_);
    const int top = static_cast<int>(content_min_.y * zoom_);
    const int right = static_cast<int>(graph_size_.x * zoom_);
    const int bottom = static_cast<int>(graph_size_.y * zoom_);
    auto clamp_axis = [](int v, int content_lo, int content_hi, int client_size, int margin) {
        const int min_pan = client_size - margin - content_hi;
        const int max_pan = margin - content_lo;
        if (min_pan <= max_pan) {
            return std::clamp(v, min_pan, max_pan);
        }
        return max_pan; /* content fits: pin start at margin */
    };
    pan.x = clamp_axis(pan.x, left, right, client.x, margin);
    pan.y = clamp_axis(pan.y, top, bottom, client.y, margin);
    return pan;
}

wxPoint SopGraphCanvas::FillHorizontalPan(wxPoint pan) const {
    const wxSize client = GetClientSize();
    if (client.x < 1) {
        return pan;
    }
    const int margin = 8;
    const int left = static_cast<int>(content_min_.x * zoom_);
    const int right = static_cast<int>(graph_size_.x * zoom_);
    const int min_pan = client.x - margin - right;
    const int max_pan = margin - left;
    /* Prefer a filled viewport: no empty gutters when the graph is wider;
     * when narrower, pin content-left so empty space is only on the right. */
    if (min_pan <= max_pan) {
        pan.x = std::clamp(pan.x, min_pan, max_pan);
    } else {
        pan.x = max_pan;
    }
    return pan;
}

std::vector<const SopGraphNode *> SopGraphCanvas::CollectFocusNodes(const std::string &step_id) const {
    std::vector<const SopGraphNode *> focus;
    for (const auto *node : steps_) {
        if (node->selected) {
            focus.push_back(node);
        }
    }
    if (!focus.empty()) {
        return focus;
    }
    for (const auto *node : steps_) {
        if (node->step_id == step_id) {
            focus.push_back(node);
            break;
        }
    }
    return focus;
}

std::vector<const SopGraphNode *> SopGraphCanvas::CollectVisibleNodes(wxPoint pan) const {
    std::vector<const SopGraphNode *> visible;
    for (const auto *node : steps_) {
        if (node && IsNodeInViewport(*node, pan)) {
            visible.push_back(node);
        }
    }
    return visible;
}

bool SopGraphCanvas::AreNodesInViewport(const std::vector<const SopGraphNode *> &nodes) const {
    return AreNodesInViewport(nodes, pan_);
}

bool SopGraphCanvas::AreNodesInViewport(const std::vector<const SopGraphNode *> &nodes, wxPoint pan) const {
    if (nodes.empty()) {
        return true;
    }
    for (const SopGraphNode *node : nodes) {
        if (!node || !IsNodeInViewport(*node, pan)) {
            return false;
        }
    }
    return true;
}

void SopGraphCanvas::ReportStatus(const wxString &message) {
    if (status_fn_) {
        status_fn_(message);
    }
}

void SopGraphCanvas::StartPanAnimation(const wxPoint &target) {
    if (target == pan_) {
        Refresh(false);
        return;
    }
    pan_anim_start_ = pan_;
    pan_anim_target_ = target;
    pan_anim_step_ = 0;
    pan_anim_timer_.Start(16);
}

void SopGraphCanvas::FinishPanAnimation() {
    pan_anim_timer_.Stop();
    pan_ = pan_anim_target_;
    pan_anim_step_ = kPanAnimSteps;
    Refresh(false);
}

void SopGraphCanvas::ScrollToStepId(const std::string &step_id, bool animated, bool force) {
    const auto focus = CollectFocusNodes(step_id);
    if (focus.empty()) {
        return;
    }
    const wxSize client = GetClientSize();
    if (client.x < 20 || client.y < 20) {
        CallAfter([this, step_id, animated, force]() {
            CallAfter([this, step_id, animated, force]() {
                ScrollToStepId(step_id, animated, force);
            });
        });
        return;
    }
    /* Already fully on screen: keep current pan (unless force). */
    if (!force && AreNodesInViewport(focus)) {
        return;
    }
    if (pan_anim_timer_.IsRunning()) {
        pan_anim_timer_.Stop();
    }
    /* Keep zoom fixed. visible(selection) → bbox(visible nodes) → center Y only;
     * X only nudges as needed, then fill so left/right are not left empty. */
    const wxPoint show_pan = PanToShowNodes(focus, pan_);
    auto visible = CollectVisibleNodes(show_pan);
    if (visible.empty()) {
        visible = focus;
    }
    wxPoint pan_target(show_pan.x, PanToCenterNodes(visible).y);
    if (!AreNodesInViewport(focus, pan_target)) {
        pan_target = PanToShowNodes(focus, pan_target);
    }
    pan_target = FillHorizontalPan(pan_target);
    pan_target = ClampPanPoint(pan_target);
    if (!AreNodesInViewport(focus, pan_target)) {
        pan_target = ClampPanPoint(PanToShowNodes(focus, pan_target));
        pan_target = FillHorizontalPan(pan_target);
        pan_target = ClampPanPoint(pan_target);
    }
    if (pan_target == pan_) {
        return;
    }
    if (animated) {
        StartPanAnimation(pan_target);
    } else {
        pan_ = pan_target;
        Refresh(false);
    }
}

bool SopGraphCanvas::IsNodeInViewport(const SopGraphNode &node) const {
    return IsNodeInViewport(node, pan_);
}

bool SopGraphCanvas::IsNodeInViewport(const SopGraphNode &node, wxPoint pan) const {
    const wxSize client = GetClientSize();
    if (client.x <= 0 || client.y <= 0) {
        return false;
    }
    const int margin = 8;
    const int left = pan.x + static_cast<int>(node.pos.x * zoom_);
    const int top = pan.y + static_cast<int>(node.pos.y * zoom_);
    const int right = left + static_cast<int>(node.size.x * zoom_);
    const int bottom = top + static_cast<int>(node.size.y * zoom_);
    return left >= margin && top >= margin && right <= client.x - margin && bottom <= client.y - margin;
}

void SopGraphCanvas::ScrollToCurrentNode(bool animated) {
    for (const auto *node : steps_) {
        if (node->is_current) {
            ScrollToStepId(node->step_id, animated);
            return;
        }
    }
}

void SopGraphCanvas::OnPanAnimTimer(wxTimerEvent &) {
    pan_anim_step_++;
    const double t = std::min(1.0, static_cast<double>(pan_anim_step_) / kPanAnimSteps);
    const double ease = 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
    pan_.x = pan_anim_start_.x + static_cast<int>((pan_anim_target_.x - pan_anim_start_.x) * ease);
    pan_.y = pan_anim_start_.y + static_cast<int>((pan_anim_target_.y - pan_anim_start_.y) * ease);
    Refresh(false);
    if (pan_anim_step_ >= kPanAnimSteps) {
        FinishPanAnimation();
    }
}

void SopGraphCanvas::SetSelectedStep(const std::string &step_id) {
    selected_step_id_ = step_id;
    selected_join_id_.clear();
    for (auto *n : steps_) {
        n->selected = n->step_id == selected_step_id_;
    }
    for (auto *j : joins_) {
        j->selected = false;
    }
    Refresh(false);
}

void SopGraphCanvas::SyncNodeStates() {
    if (!engine_ || steps_.empty()) {
        return;
    }
    const auto &order = engine_->active_steps();
    std::map<std::string, size_t> path_index;
    for (size_t i = 0; i < order.size(); i++) {
        path_index[order[i]] = i;
    }
    for (auto *node : steps_) {
        node->included = engine_->is_included(node->step_id);
        node->on_active_path = path_index.count(node->step_id) > 0;
        node->started = engine_->is_started(node->step_id);
        node->is_current = node->on_active_path && path_index[node->step_id] == engine_->current_index();
        node->selected = node->step_id == selected_step_id_;
        if (node->on_active_path) {
            node->path_index = path_index[node->step_id];
        }
        const SopStep &step = engine_->definition().steps.at(node->step_id);
        node->show_check = step.is_action() && engine_->is_complete(node->step_id);
        node->show_error = step.status == SopStepStatus::Error;
        node->has_input_variables = step_has_input_variables(step);
    }
    /* Refresh edge active flags when the active branch/path changes. */
    RewireEdges();
    Refresh(false);
}

void SopGraphCanvas::Rebuild() {
    RelayoutIfNeeded();
}

void SopGraphCanvas::RedrawGraph() {
    zoom_ = default_zoom_;
    user_panned_ = false;
    layout_cols_key_ = 0;
    if (!design_mode_) {
        design_pos_.clear();
    }
    RelayoutIfNeeded();
    CenterPan();
    ScrollToCurrentNode(false);
}

bool SopGraphCanvas::ShouldShowStep(const std::string &step_id) const {
    if (!engine_) {
        return true;
    }
    if (!show_ignored_ && engine_->is_config_ignored(step_id)) {
        return false;
    }
    if (!show_excluded_ && engine_->is_choice_excluded(step_id)) {
        return false;
    }
    return true;
}

void SopGraphCanvas::SetShowExcludedNodes(bool show) {
    if (show_excluded_ == show) {
        return;
    }
    show_excluded_ = show;
    layout_cols_key_ = 0;
    RelayoutIfNeeded();
    Refresh(false);
}

void SopGraphCanvas::SetShowIgnoredNodes(bool show) {
    if (show_ignored_ == show) {
        return;
    }
    show_ignored_ = show;
    layout_cols_key_ = 0;
    RelayoutIfNeeded();
    Refresh(false);
}

void SopGraphCanvas::SetDesignMode(bool enabled) {
    if (design_mode_ == enabled) {
        return;
    }
    design_mode_ = enabled;
    drag_node_ = -1;
    drag_join_ = -1;
    if (!design_mode_) {
        /* Keep current node positions — do not RelayoutGraph on exit. */
        RememberDesignPositions();
        hidden_step_ids_.clear();
        model_.aliases().clear();
        FinalizeGraphTopology();
        ApplyDesignPositions();
        UpdateGraphExtents();
        ReportStatus(wxString::FromUTF8("Design mode off."));
        SetCursor(wxCursor(wxCURSOR_HAND));
    } else {
        RememberDesignPositions();
        ReportStatus(wxString::FromUTF8("Design mode on — drag nodes; Del = placeholder join."));
        SetCursor(wxCursor(wxCURSOR_SIZING));
    }
    Refresh(false);
}

wxString SopGraphCanvas::JoinKindLabel(SopJoinKind kind) const {
    switch (kind) {
    case SopJoinKind::MultiParent:
        return wxString::FromUTF8("Multi-parent join");
    case SopJoinKind::Placeholder:
        return wxString::FromUTF8("Placeholder join");
    case SopJoinKind::ShareReduced:
        return wxString::FromUTF8("Share-reduced join");
    case SopJoinKind::ConJoin:
        return wxString::FromUTF8("Con-join");
    }
    return wxString::FromUTF8("Joining node");
}

void SopGraphCanvas::SelectJoin(int join_index) {
    if (join_index < 0 || join_index >= static_cast<int>(joins_.size())) {
        return;
    }
    SopGraphJoin &join = *joins_[static_cast<size_t>(join_index)];
    selected_join_id_ = join.id;
    selected_step_id_.clear();
    for (auto *n : steps_) {
        n->selected = false;
    }
    for (auto *j : joins_) {
        j->selected = j->id == selected_join_id_;
    }
    if (join_select_) {
        join_select_(join);
    }
    Refresh(false);
}

void SopGraphCanvas::RevealAllHidden() {
    if (hidden_step_ids_.empty() && model_.aliases().empty()) {
        ReportStatus(wxString::FromUTF8("No hidden nodes to reveal."));
        return;
    }
    /* Flatten: restore every Del-hidden step; relayout rebuilds joins without reductions. */
    hidden_step_ids_.clear();
    model_.aliases().clear();
    selected_join_id_.clear();
    layout_cols_key_ = 0;
    RelayoutIfNeeded();
    ReportStatus(wxString::FromUTF8("Revealed all hidden nodes."));
    Refresh(false);
}

void SopGraphCanvas::ToggleSelectedPlaceholder() {
    if (!design_mode_ || !engine_) {
        return;
    }

    /* Del on a selected join that is a placeholder → restore its members. */
    if (!selected_join_id_.empty()) {
        for (const auto *join : joins_) {
            if (join->id != selected_join_id_) {
                continue;
            }
            if (join->join_kind == SopJoinKind::Placeholder || join->join_kind == SopJoinKind::ConJoin ||
                join->join_kind == SopJoinKind::ShareReduced) {
                std::vector<const SopGraphJoin *> stack{join};
                while (!stack.empty()) {
                    const SopGraphJoin *j = stack.back();
                    stack.pop_back();
                    for (const std::string &mid : j->member_ids) {
                        hidden_step_ids_.erase(mid);
                    }
                    for (const auto &inner : j->inner) {
                        if (inner) stack.push_back(inner.get());
                    }
                }
                selected_join_id_.clear();
                ReportStatus(wxString::FromUTF8("Restored hidden steps from joining node."));
                layout_cols_key_ = 0;
                RelayoutIfNeeded();
                Refresh(false);
                return;
            }
        }
    }

    std::string id = selected_step_id_;
    if (id.empty() && tab_focus_node_ >= 0 && tab_focus_node_ < static_cast<int>(steps_.size())) {
        id = steps_[static_cast<size_t>(tab_focus_node_)]->step_id;
    }
    if (id.empty()) {
        return;
    }
    if (hidden_step_ids_.count(id)) {
        hidden_step_ids_.erase(id);
        ReportStatus(wxString::Format(wxString::FromUTF8("%s restored as a step node."),
                                      wxString::FromUTF8(id)));
    } else {
        hidden_step_ids_.insert(id);
        ReportStatus(wxString::Format(wxString::FromUTF8("%s hidden behind a placeholder join."),
                                      wxString::FromUTF8(id)));
    }
    layout_cols_key_ = 0;
    RelayoutIfNeeded();
    Refresh(false);
}

void SopGraphCanvas::OnSize(wxSizeEvent &evt) {
    evt.Skip();
    if (!engine_) {
        return;
    }
    /* Keep pan_.x/y so the graph stays visually fixed to the viewport left;
     * only column wrapping may change with width. */
    RelayoutIfNeeded();
    Refresh(false);
}

void SopGraphCanvas::OnMouseWheel(wxMouseEvent &evt) {
    if (pan_anim_timer_.IsRunning()) {
        pan_anim_timer_.Stop();
    }
    if (evt.ControlDown()) {
        const double old_zoom = zoom_;
        if (evt.GetWheelRotation() > 0) {
            zoom_ = std::min(2.5, zoom_ * 1.1);
        } else {
            zoom_ = std::max(0.35, zoom_ / 1.1);
        }
        const wxPoint mouse = evt.GetPosition();
        pan_.x = mouse.x - static_cast<int>((mouse.x - pan_.x) * (zoom_ / old_zoom));
        pan_.y = mouse.y - static_cast<int>((mouse.y - pan_.y) * (zoom_ / old_zoom));
        RelayoutIfNeeded();
    } else {
        /* Wheel pans vertically; delta scales with the OS wheel line size. */
        const int delta = evt.GetWheelRotation() * 40 / std::max(1, evt.GetWheelDelta());
        pan_.y += delta;
    }
    user_panned_ = true;
    ClampPan();
    Refresh(false);
}

void SopGraphCanvas::ShowNodeContextMenu(const wxPoint &screen_pos, const std::string &step_id) {
    context_step_id_ = step_id;
    const SopStep &step = engine_->definition().steps.at(step_id);
    wxMenu menu;
    auto *excluded = AppendCheckMenuItem(&menu, ID_CTX_EXCLUDED, wxString::FromUTF8("Excluded"), "trash");
    excluded->Check(engine_->is_excluded(step_id));
    const SopGraphNode *node = nullptr;
    for (const auto *n : steps_) {
        if (n->step_id == step_id) {
            node = n;
            break;
        }
    }
    wxMenuItem *move_item =
        AppendMenuItem(&menu, ID_CTX_MOVE_HERE, wxString::FromUTF8("Move to here"), "map-pin");
    if (!node || !node->on_active_path) {
        move_item->Enable(false);
    }
    wxString cmd_label = wxString::FromUTF8("Execute");
    const char *cmd_icon = "bolt"; /* distinct from Run (player-play) */
    if (step.is_paste_get()) {
        cmd_label = wxString::FromUTF8("Get");
        cmd_icon = "download";
    } else if (step.is_codex()) {
        cmd_label = wxString::FromUTF8("Code");
        cmd_icon = "copy";
    } else if (step.is_prompt_copy()) {
        cmd_label = wxString::FromUTF8("Get");
        cmd_icon = "copy";
    } else if (!step.is_automatable()) {
        cmd_label = wxString::FromUTF8("Make");
        cmd_icon = "player-skip-forward";
    }
    AppendMenuItem(&menu, ID_CTX_EXECUTE, cmd_label, cmd_icon);
    menu.AppendSeparator();
    AppendMenuItem(&menu, ID_REDRAW, wxString::FromUTF8("Redraw"), "refresh");
    PopupMenu(&menu, screen_pos);
}

void SopGraphCanvas::MoveLocationToNode(int node_index) {
    if (node_index < 0 || node_index >= static_cast<int>(steps_.size()) || !move_to_fn_) {
        return;
    }
    SopGraphNode &node = *steps_[static_cast<size_t>(node_index)];
    selected_step_id_ = node.step_id;
    tab_focus_node_ = node_index;
    for (auto *n : steps_) {
        n->selected = n->step_id == selected_step_id_;
    }
    if (node.on_active_path) {
        move_to_fn_(node.step_id, node.path_index);
        ReportStatus(wxString::Format(wxString::FromUTF8("Location set to %s."),
                                      wxString::FromUTF8(node.step_id)));
    } else {
        ReportStatus(wxString::FromUTF8("Cannot set location: step is not on the active path."));
    }
    Refresh(false);
}

void SopGraphCanvas::OnMouseDown(wxMouseEvent &evt) {
    SetFocus();
    if (evt.RightDown()) {
        return;
    }

    const wxPoint gpt = ScreenToGraph(evt.GetPosition());
    const int join_hit = HitTestJoin(gpt);
    if (join_hit >= 0) {
        SelectJoin(join_hit);
        if (design_mode_) {
            drag_join_ = join_hit;
            drag_grab_ = gpt - wxPoint(joins_[static_cast<size_t>(join_hit)]->pos.x, joins_[static_cast<size_t>(join_hit)]->pos.y);
            if (pan_anim_timer_.IsRunning()) {
                pan_anim_timer_.Stop();
            }
            CaptureMouse();
            SetCursor(wxCursor(wxCURSOR_SIZING));
        }
        return;
    }
    const int hit = HitTestNode(gpt);
    if (hit >= 0) {
        /* Copy before any handler — activate_branch → RefreshAll rebuilds nodes. */
        const std::string step_id = steps_[static_cast<size_t>(hit)]->step_id;
        const int seq = steps_[static_cast<size_t>(hit)]->seq;
        const bool on_path = steps_[static_cast<size_t>(hit)]->on_active_path;
        const bool included = steps_[static_cast<size_t>(hit)]->included;
        const auto &def = engine_->definition();
        const auto git = def.branch_groups.find(seq);

        /* Always select + preview — including config-disabled / grayed nodes. */
        selected_step_id_ = step_id;
        selected_join_id_.clear();
        tab_focus_node_ = hit;
        for (auto *n : steps_) {
            n->selected = n->step_id == selected_step_id_;
        }
        for (auto *j : joins_) {
            j->selected = false;
        }
        if (step_select_) {
            step_select_(step_id);
        }

        /* Selective path: only the bottom-right state icon switches the active
         * alternative (body click previews only). Require-* disabled stay previewable. */
        const bool on_state_icon = HitTestNodeStateIcon(gpt) == hit;
        if (on_state_icon && !design_mode_ && git != def.branch_groups.end() &&
            git->second.step_ids.size() > 1 && branch_activate_fn_) {
            const auto sit = def.steps.find(step_id);
            const bool config_ok =
                sit != def.steps.end() &&
                step_satisfies_config(sit->second.require, engine_->suite_config());
            if (config_ok && (!included || !on_path)) {
                branch_activate_fn_(seq, step_id);
                /* RefreshAll re-selects/previews; node pointers are new. */
                return;
            }
        }
        if (design_mode_) {
            /* Re-resolve hit after any incidental refresh. */
            int drag_hit = HitTestNode(gpt);
            if (drag_hit < 0) {
                for (int i = 0; i < static_cast<int>(steps_.size()); i++) {
                    if (steps_[static_cast<size_t>(i)]->step_id == step_id) {
                        drag_hit = i;
                        break;
                    }
                }
            }
            if (drag_hit >= 0) {
                drag_node_ = drag_hit;
                drag_grab_ = gpt - wxPoint(steps_[static_cast<size_t>(drag_hit)]->pos.x,
                                          steps_[static_cast<size_t>(drag_hit)]->pos.y);
                if (pan_anim_timer_.IsRunning()) {
                    pan_anim_timer_.Stop();
                }
                CaptureMouse();
                SetCursor(wxCursor(wxCURSOR_SIZING));
            }
        }
        Refresh(false);
        return;
    }

    panning_ = true;
    user_panned_ = true;
    if (pan_anim_timer_.IsRunning()) {
        pan_anim_timer_.Stop();
    }
    pan_start_ = evt.GetPosition();
    pan_origin_ = pan_;
    CaptureMouse();
    SetCursor(design_mode_ ? wxCursor(wxCURSOR_SIZING) : wxCursor(wxCURSOR_HAND));
}

void SopGraphCanvas::OnMouseDClick(wxMouseEvent &evt) {
    SetFocus();
    const int hit = HitTestNode(ScreenToGraph(evt.GetPosition()));
    if (hit >= 0) {
        MoveLocationToNode(hit);
        return;
    }
    evt.Skip();
}

void SopGraphCanvas::OnMouseUp(wxMouseEvent &) {
    if (drag_node_ >= 0 || drag_join_ >= 0) {
        RememberDesignPositions();
        drag_node_ = -1;
        drag_join_ = -1;
        if (HasCapture()) {
            ReleaseMouse();
        }
        SetCursor(design_mode_ ? wxCursor(wxCURSOR_SIZING) : wxCursor(wxCURSOR_HAND));
        return;
    }
    if (panning_) {
        panning_ = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
        SetCursor(design_mode_ ? wxCursor(wxCURSOR_SIZING) : wxCursor(wxCURSOR_HAND));
    }
}

void SopGraphCanvas::OnMouseMove(wxMouseEvent &evt) {
    if (drag_join_ >= 0 && drag_join_ < static_cast<int>(joins_.size())) {
        const wxPoint gpt = ScreenToGraph(evt.GetPosition());
        SopGraphJoin &join = *joins_[static_cast<size_t>(drag_join_)];
        join.pos = sopgraph::GraphPoint(gpt.x - drag_grab_.x, gpt.y - drag_grab_.y);
        RewireEdges();
        UpdateGraphExtents();
        Refresh(false);
        return;
    }
    if (drag_node_ >= 0 && drag_node_ < static_cast<int>(steps_.size())) {
        const wxPoint gpt = ScreenToGraph(evt.GetPosition());
        SopGraphNode &node = *steps_[static_cast<size_t>(drag_node_)];
        node.pos = sopgraph::GraphPoint(gpt.x - drag_grab_.x, gpt.y - drag_grab_.y);
        design_pos_[node.step_id] = wxPoint(node.pos.x, node.pos.y);
        model_.adjust_multi_parent_hubs();
        RewireEdges();
        UpdateGraphExtents();
        Refresh(false);
        return;
    }
    if (panning_) {
        pan_ = pan_origin_ + (evt.GetPosition() - pan_start_);
        ClampPan();
        Refresh(false);
        return;
    }
    evt.SetEventObject(this);
    const wxPoint gpt = ScreenToGraph(evt.GetPosition());
    const int jhit = HitTestJoin(gpt);
    if (jhit >= 0) {
        UpdateHover(-1);
        UpdateJoinHover(jhit);
        SetCursor(design_mode_ ? wxCursor(wxCURSOR_SIZING) : wxCursor(wxCURSOR_HAND));
        return;
    }
    UpdateJoinHover(-1);
    const int hit = HitTestNode(gpt);
    UpdateHover(hit);
    if (design_mode_) {
        SetCursor(wxCursor(wxCURSOR_SIZING)); /* four-arrow move */
    } else {
        SetCursor(wxCursor(wxCURSOR_HAND)); /* pointer in run mode */
    }
}

void SopGraphCanvas::OnMouseEnter(wxMouseEvent &evt) {
    UpdateHover(HitTestNode(ScreenToGraph(evt.GetPosition())));
}

void SopGraphCanvas::OnMouseLeave(wxMouseEvent &) {
    const wxPoint client = ScreenToClient(wxGetMousePosition());
    if (GetClientRect().Contains(client)) {
        UpdateHover(HitTestNode(ScreenToGraph(client)));
        return;
    }
    UpdateHover(-1);
}

void SopGraphCanvas::OnKeyDown(wxKeyEvent &evt) {
    if (steps_.empty()) {
        return;
    }
    if (evt.GetKeyCode() == WXK_TAB) {
        if (tab_focus_node_ < 0) {
            tab_focus_node_ = 0;
        } else {
            tab_focus_node_ = (tab_focus_node_ + (evt.ShiftDown() ? -1 : 1) + static_cast<int>(steps_.size())) %
                              static_cast<int>(steps_.size());
        }
        for (size_t i = 0; i < steps_.size(); i++) {
            steps_[i]->hovered = static_cast<int>(i) == tab_focus_node_;
        }
        Refresh(false);
        evt.Skip();
        return;
    }
    if (evt.GetKeyCode() == WXK_RETURN || evt.GetKeyCode() == WXK_NUMPAD_ENTER) {
        int idx = tab_focus_node_;
        if (idx < 0 && !selected_step_id_.empty()) {
            for (size_t i = 0; i < steps_.size(); i++) {
                if (steps_[i]->step_id == selected_step_id_) {
                    idx = static_cast<int>(i);
                    break;
                }
            }
        }
        if (idx < 0) {
            idx = HitTestNode(ScreenToGraph(ScreenToClient(wxGetMousePosition())));
        }
        MoveLocationToNode(idx);
        return;
    }
    if (evt.GetKeyCode() == ' ') {
        int idx = tab_focus_node_ >= 0 ? tab_focus_node_ : HitTestNode(ScreenToGraph(ScreenToClient(wxGetMousePosition())));
        if (idx < 0 && !engine_->active_steps().empty()) {
            const std::string &cur = engine_->active_steps()[engine_->current_index()];
            for (size_t i = 0; i < steps_.size(); i++) {
                if (steps_[i]->step_id == cur) {
                    idx = static_cast<int>(i);
                    break;
                }
            }
        }
        if (idx >= 0) {
            SopGraphNode &node = *steps_[static_cast<size_t>(idx)];
            selected_step_id_ = node.step_id;
            tab_focus_node_ = idx;
            for (auto *n : steps_) {
                n->selected = n->step_id == selected_step_id_;
                n->hovered = false;
            }
            if (step_select_) {
                step_select_(node.step_id);
            }
            Refresh(false);
        }
        return;
    }
    if (design_mode_ && (evt.GetKeyCode() == WXK_DELETE || evt.GetKeyCode() == WXK_NUMPAD_DELETE)) {
        ToggleSelectedPlaceholder();
        return;
    }
    evt.Skip();
}

void SopGraphCanvas::OnContextMenu(wxContextMenuEvent &evt) {
    wxPoint client;
    const wxPoint pos = evt.GetPosition();
    if (pos.x == -1 && pos.y == -1) {
        client = wxPoint(GetClientSize().x / 2, GetClientSize().y / 2);
    } else {
        client = ScreenToClient(pos);
    }
    const int hit = HitTestNode(ScreenToGraph(client));
    if (hit >= 0) {
        ShowNodeContextMenu(client, steps_[static_cast<size_t>(hit)]->step_id);
    } else {
        wxMenu menu;
        AppendMenuItem(&menu, ID_REDRAW, wxString::FromUTF8("Redraw"), "refresh");
        PopupMenu(&menu, client);
    }
}

void SopGraphCanvas::OnRedraw(wxCommandEvent &) {
    RedrawGraph();
    ReportStatus(wxString::FromUTF8("Graph redrawn."));
}

void SopGraphCanvas::OnCtxExcluded(wxCommandEvent &evt) {
    if (context_step_id_.empty() || !exclude_fn_) {
        return;
    }
    exclude_fn_(context_step_id_, evt.IsChecked());
    ReportStatus(wxString::Format(wxString::FromUTF8("%s %s."),
                                  evt.IsChecked() ? wxString::FromUTF8("Excluded")
                                                  : wxString::FromUTF8("Included"),
                                  wxString::FromUTF8(context_step_id_)));
}

void SopGraphCanvas::OnCtxMoveHere(wxCommandEvent &) {
    if (context_step_id_.empty() || !move_to_fn_) {
        return;
    }
    for (const auto *node : steps_) {
        if (node->step_id == context_step_id_ && node->on_active_path) {
            move_to_fn_(node->step_id, node->path_index);
            ReportStatus(wxString::Format(wxString::FromUTF8("Location set to %s."),
                                          wxString::FromUTF8(node->step_id)));
            return;
        }
    }
    ReportStatus(wxString::FromUTF8("Cannot set location: step is not on the active path."));
}

void SopGraphCanvas::OnCtxExecute(wxCommandEvent &) {
    if (context_step_id_.empty() || !execute_fn_) {
        return;
    }
    ReportStatus(wxString::Format(wxString::FromUTF8("Running %s…"),
                                  wxString::FromUTF8(context_step_id_)));
    execute_fn_(context_step_id_);
}

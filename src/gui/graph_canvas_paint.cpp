/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/graph_canvas.hpp"
#include "gui/graph_canvas_layout.hpp"
#include "gui/graph_style.hpp"

#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <utility>

int SopGraphCanvas::MaxColumnsThatFit() const {
    int client_w = GetClientSize().x;
    if (client_w <= 0 && GetParent()) {
        client_w = GetParent()->GetClientSize().x - 24;
    }
    if (client_w <= 0) {
        client_w = 800;
    }
    /* Prefer normal column pitch; branch gaps are occasional, not every column.
     * Reserve Z-wrap gutters so row-wrap edges are not clipped at the viewport. */
    const int col_pitch = kMaxNodeW + kColGap;
    const int usable =
        static_cast<int>(client_w / zoom_) - kLayoutFitMargin * 2 - kWrapGutter * 2;
    return std::max(1, usable / col_pitch);
}

int SopGraphCanvas::LayoutColumnsPerRow() const {
    return MaxColumnsThatFit();
}

int SopGraphCanvas::LayoutColumnsKey() const {
    const int cols = cols_per_row_ > 0 ? cols_per_row_ : MaxColumnsThatFit();
    return cols * 1000 + static_cast<int>(zoom_ * 100);
}

void SopGraphCanvas::RelayoutIfNeeded() {
    if (design_mode_ && !steps_.empty()) {
        /* Design mode keeps manual positions; only refresh joins/edges on resize. */
        FinalizeGraphTopology();
        UpdateGraphExtents();
        return;
    }

    /* Row-first pixel wrap inside LayoutGraph — reflow on resize so columns that
     * would sit past the viewport move to the next row (and unwrap when wider). */
    cols_per_row_ = MaxColumnsThatFit();
    LayoutGraph();
    layout_cols_key_ = LayoutColumnsKey();
}

void SopGraphCanvas::CenterPan() {
    const wxSize client = GetClientSize();
    if (client.x <= 0 || client.y <= 0) {
        pan_ = wxPoint(0, 0);
        return;
    }
    const int left = static_cast<int>(content_min_.x * zoom_);
    const int top = static_cast<int>(content_min_.y * zoom_);
    const int right = static_cast<int>(graph_size_.x * zoom_);
    const int bottom = static_cast<int>(graph_size_.y * zoom_);
    pan_.x = (client.x - (right - left)) / 2 - left;
    pan_.y = (client.y - (bottom - top)) / 2 - top;
}

void SopGraphCanvas::ClampPan() {
    pan_ = ClampPanPoint(pan_);
}

void SopGraphCanvas::ApplyDesignPositions() {
    /* Keep manual positions after leaving Design mode (exit must not re-layout). */
    if (design_pos_.empty()) {
        return;
    }
    for (auto *node : steps_) {
        const auto it = design_pos_.find(node->step_id);
        if (it != design_pos_.end()) {
            node->pos = sopgraph::GraphPoint(it->second.x, it->second.y);
        }
    }
}

void SopGraphCanvas::RememberDesignPositions() {
    design_pos_.clear();
    for (const auto *node : steps_) {
        design_pos_[node->step_id] = wxPoint(node->pos.x, node->pos.y);
    }
}

void SopGraphCanvas::RefreshNodeCaches() {
    steps_.clear();
    joins_.clear();
    for (auto &n : model_.nodes()) {
        if (auto *s = sopgraph::as_step(n.get())) {
            steps_.push_back(s);
        } else if (auto *j = sopgraph::as_join(n.get())) {
            joins_.push_back(j);
        }
    }
}

void SopGraphCanvas::RewireEdges() {
    if (!engine_) {
        return;
    }
    model_.wire_edges(engine_->definition());
}

void SopGraphCanvas::FinalizeGraphTopology() {
    if (!engine_) {
        RefreshNodeCaches();
        return;
    }
    const SopDefinition &def = engine_->definition();
    std::set<std::string> active;
    for (auto &n : model_.nodes()) {
        if (auto *s = sopgraph::as_step(n.get()); s && s->on_active_path) {
            active.insert(s->step_id);
        }
    }
    model_.bind_hub_io(def, active);
    /* View filters (Require-* ignored / unchosen Select) use the same hide path
     * as Design Del: place steps, apply_hidden → Placeholder, reduce_joins. */
    std::set<std::string> hide = design_mode_ ? hidden_step_ids_ : std::set<std::string>{};
    for (const auto &kv : def.steps) {
        if (!ShouldShowStep(kv.first)) {
            hide.insert(kv.first);
        }
    }
    model_.apply_hidden(def, hide);
    model_.reduce_joins();
    if (design_mode_) {
        model_.adjust_multi_parent_hubs();
    }
    model_.wire_edges(def);
    RefreshNodeCaches();
    for (auto *j : joins_) {
        j->selected = j->id == selected_join_id_;
    }
}

void SopGraphCanvas::UpdateGraphExtents() {
    int min_x = kMarginX;
    int min_y = kMarginY;
    int max_x = kMarginX;
    int max_y = kMarginY;
    bool any = false;
    for (const auto *node : steps_) {
        if (!node || node->hidden) continue;
        if (!any) {
            min_x = node->pos.x;
            min_y = node->pos.y;
            max_x = node->pos.x + node->size.x;
            max_y = node->pos.y + node->size.y;
            any = true;
        } else {
            min_x = std::min(min_x, node->pos.x);
            min_y = std::min(min_y, node->pos.y);
            max_x = std::max(max_x, node->pos.x + node->size.x);
            max_y = std::max(max_y, node->pos.y + node->size.y);
        }
    }
    for (const auto &edge : model_.edges()) {
        for (const auto &gp : edge.points) {
            min_x = std::min(min_x, gp.x);
            min_y = std::min(min_y, gp.y);
            max_x = std::max(max_x, gp.x);
            max_y = std::max(max_y, gp.y);
        }
    }
    for (const auto *j : joins_) {
        if (!j) continue;
        min_x = std::min(min_x, j->pos.x);
        min_y = std::min(min_y, j->pos.y);
        max_x = std::max(max_x, j->pos.x + j->size.x);
        max_y = std::max(max_y, j->pos.y + j->size.y);
    }
    /* Do not auto-shift content when dragging past the left/top margin — that
     * felt like the viewport panning and yanked nodes far away. Keep the real
     * bbox and let ClampPan reach nodes above/left of the origin. */
    content_min_.x = min_x;
    content_min_.y = min_y;
    graph_size_.x = max_x + kLayoutFitMargin + kWrapGutter;
    graph_size_.y = std::max(max_y + kMarginY, min_y + 140);
    if (design_mode_ || !design_pos_.empty()) {
        RememberDesignPositions();
    }
}

void SopGraphCanvas::LayoutGraph() {
    model_.clear();
    steps_.clear();
    joins_.clear();
    if (!engine_) {
        return;
    }

    wxClientDC dc(this);
    dc.SetFont(NodeFont(GetFont()));

    if (cols_per_row_ < 1) {
        cols_per_row_ = MaxColumnsThatFit();
    }

    const SopDefinition &def = engine_->definition();
    const auto &order = engine_->active_steps();

    std::map<std::string, size_t> path_index;
    for (size_t i = 0; i < order.size(); i++) {
        path_index[order[i]] = i;
    }

    enum class FlowKind { Steps, Hub };
    struct FlowCol {
        FlowKind kind = FlowKind::Steps;
        int seq = 0; /* primary seq for Steps; unused for Hub */
        std::string hub_id;
        int flow_index = 0;
        int wrap_row = 0;
        int wrap_col = 0;
        int col_w = kMinNodeW;
        int col_h = 0;
        int x = 0;
        bool is_options_group = false; /* same-seq a/z… options column */
        wxRect box;
        wxPoint port_left;
        wxPoint port_right;
        std::vector<std::string> step_ids;
        std::map<std::string, NodeMeasure> measures;
        std::vector<SopGraphNode *> nodes;
    };

    /* Hub structure exists before layout: stack parents vertically (centered),
     * place hub in the next column (with kHubGap), skip absorbed parent seqs.
     * That pushes following nodes so the hub has room. */
    std::set<int> skip_seqs;
    std::map<int, const SopJoinHub *> hub_after_min_seq;
    for (const SopJoinHub &hub : def.join_hubs) {
        std::vector<int> parent_seqs;
        for (const std::string &ps : hub.parents) {
            const std::string pid = find_step_id_by_short(def, ps);
            if (!pid.empty()) {
                parent_seqs.push_back(def.steps.at(pid).seq);
            }
        }
        std::sort(parent_seqs.begin(), parent_seqs.end());
        parent_seqs.erase(std::unique(parent_seqs.begin(), parent_seqs.end()), parent_seqs.end());
        if (parent_seqs.empty()) {
            continue;
        }
        const int min_seq = parent_seqs.front();
        for (size_t i = 1; i < parent_seqs.size(); i++) {
            skip_seqs.insert(parent_seqs[i]);
        }
        hub_after_min_seq[min_seq] = &hub;
    }

    std::vector<FlowCol> columns;
    int flow_index = 0;
    for (int seq : def.seq_order) {
        if (skip_seqs.count(seq)) {
            continue;
        }
        const auto git = def.branch_groups.find(seq);
        if (git == def.branch_groups.end() && !hub_after_min_seq.count(seq)) {
            continue;
        }

        FlowCol col;
        col.kind = FlowKind::Steps;
        col.seq = seq;
        col.flow_index = flow_index++;

        /* Include view-filtered steps so apply_hidden/reduce_joins can bridge
         * (same machinery as Design Del). Omit them from the canvas paint via
         * StepNode::hidden. */
        if (hub_after_min_seq.count(seq)) {
            const SopJoinHub *hub = hub_after_min_seq[seq];
            std::vector<std::pair<int, std::string>> shown;
            std::vector<std::pair<int, std::string>> filtered;
            for (const std::string &ps : hub->parents) {
                const std::string pid = find_step_id_by_short(def, ps);
                if (pid.empty()) {
                    continue;
                }
                (ShouldShowStep(pid) ? shown : filtered).emplace_back(def.steps.at(pid).seq, pid);
            }
            std::sort(shown.begin(), shown.end());
            std::sort(filtered.begin(), filtered.end());
            for (const auto &it : shown) {
                col.step_ids.push_back(it.second);
            }
            /* Always keep filtered parents in the model for apply_hidden rewire. */
            for (const auto &it : filtered) {
                col.step_ids.push_back(it.second);
            }
            col.is_options_group = false; /* hub parents: vertical stack, not options fan */
        } else if (git != def.branch_groups.end()) {
            std::vector<std::string> filtered;
            for (const std::string &id : git->second.step_ids) {
                if (ShouldShowStep(id)) {
                    col.step_ids.push_back(id);
                } else {
                    filtered.push_back(id);
                }
            }
            if (col.step_ids.empty()) {
                col.step_ids = std::move(filtered);
            } else {
                /* Partial filter: still place siblings for apply_hidden. */
                col.step_ids.insert(col.step_ids.end(), filtered.begin(), filtered.end());
            }
            int shown_n = 0;
            for (const std::string &id : col.step_ids) {
                if (ShouldShowStep(id)) {
                    shown_n++;
                }
            }
            col.is_options_group = shown_n > 1;
        }

        if (col.step_ids.empty() && !hub_after_min_seq.count(seq)) {
            continue;
        }

        if (!col.step_ids.empty()) {
            bool any_shown = false;
            for (const std::string &id : col.step_ids) {
                if (ShouldShowStep(id)) {
                    any_shown = true;
                    const NodeMeasure m = MeasureNode(def.steps.at(id), id, engine_, dc);
                    col.measures[id] = m;
                    col.col_w = std::max(col.col_w, m.size.x);
                    col.col_h += m.size.y;
                } else {
                    /* Compact stand-in; apply_hidden replaces with Placeholder. */
                    NodeMeasure m;
                    m.size = wxSize(kHubColW, kHubColW);
                    m.title_text = wxString::FromUTF8(def.steps.at(id).display_title());
                    col.measures[id] = m;
                    if (!any_shown) {
                        col.col_w = std::max(col.col_w, kHubColW);
                        col.col_h += kHubColW;
                    }
                }
            }
            if (any_shown) {
                int shown_n = 0;
                for (const std::string &id : col.step_ids) {
                    if (ShouldShowStep(id)) {
                        shown_n++;
                    }
                }
                if (shown_n > 1) {
                    col.col_h += (shown_n - 1) * kBranchGap;
                }
            } else if (col.step_ids.size() > 1) {
                /* All filtered: one compact site for the whole group. */
                col.col_w = kHubColW;
                col.col_h = kHubColW;
            }
            columns.push_back(col);
        }

        if (hub_after_min_seq.count(seq)) {
            FlowCol hcol;
            hcol.kind = FlowKind::Hub;
            hcol.hub_id = hub_after_min_seq[seq]->id;
            hcol.flow_index = flow_index++;
            hcol.col_w = kHubColW;
            hcol.col_h = kHubColW;
            columns.push_back(hcol);
        }
    }

    /* Row-first wrap by pixel width: fill row1, then row2, … Keep parent-stack+hub together.
     * Leave kWrapGutter on both sides so Z-wrap folds stay inside the viewport. */
    {
        const wxSize client = GetClientSize();
        const int row_budget =
            client.x > 0
                ? std::max(kFlowLeft + kMinNodeW,
                           static_cast<int>(client.x / zoom_) - kLayoutFitMargin - kWrapGutter)
                : (cols_per_row_ > 0 ? cols_per_row_ : 6) * (kMaxNodeW + kColGap);
        int row = 0;
        int x = kFlowLeft;
        int slot = 0;
        auto gap_after = [](const FlowCol &c, const FlowCol *next) {
            if (c.kind == FlowKind::Hub || (next && next->kind == FlowKind::Hub)) {
                return kHubGap;
            }
            if (c.is_options_group || (next && next->is_options_group)) {
                return kBranchColGap;
            }
            return kColGap;
        };
        for (size_t i = 0; i < columns.size(); i++) {
            const bool pair_with_hub =
                columns[i].kind == FlowKind::Steps && i + 1 < columns.size() &&
                columns[i + 1].kind == FlowKind::Hub;
            int block_w = columns[i].col_w;
            if (pair_with_hub) {
                block_w += kHubGap + columns[i + 1].col_w;
            }
            if (x > kFlowLeft && x + block_w > row_budget) {
                row++;
                x = kFlowLeft;
                slot = 0;
            }
            columns[i].wrap_row = row;
            columns[i].wrap_col = slot++;
            columns[i].x = x;
            x += columns[i].col_w + gap_after(columns[i], pair_with_hub ? &columns[i + 1] : nullptr);
            if (pair_with_hub) {
                columns[i + 1].wrap_row = row;
                columns[i + 1].wrap_col = slot++;
                columns[i + 1].x = x;
                const FlowCol *after_hub = (i + 2 < columns.size()) ? &columns[i + 2] : nullptr;
                x += columns[i + 1].col_w + gap_after(columns[i + 1], after_hub);
                i++; /* consumed hub */
            }
        }
    }

    /* Place row-by-row: each row's Y comes from the previous row's actual
     * bounding rect (supports any number of stacked option nodes). */
    std::map<int, std::vector<FlowCol *>> row_cols;
    for (FlowCol &col : columns) {
        row_cols[col.wrap_row].push_back(&col);
    }

    int y_cursor = kMarginY;
    for (auto &rkv : row_cols) {
        std::vector<FlowCol *> &cols = rkv.second;
        int row_h = 0;
        for (FlowCol *col : cols) {
            row_h = std::max(row_h, col->col_h);
        }
        const int base_y = y_cursor;

        for (FlowCol *col : cols) {
            if (col->kind == FlowKind::Hub) {
                const int y = base_y + (row_h - col->col_h) / 2;
                auto join = std::make_unique<sopgraph::JoinNode>();
                join->id = col->hub_id;
                join->join_kind = SopJoinKind::MultiParent;
                join->size = sopgraph::GraphSize(kHubColW, kHubColW);
                join->pos = sopgraph::GraphPoint(col->x + (col->col_w - kHubColW) / 2,
                                                 y + (col->col_h - kHubColW) / 2);
                const int mid_y = join->pos.y + join->size.y / 2;
                model_.add_join(std::move(join));
                col->box = wxRect(col->x, y, col->col_w, col->col_h);
                col->port_left = wxPoint(col->box.GetLeft(), mid_y);
                col->port_right = wxPoint(col->box.GetRight(), mid_y);
                continue;
            }

            const int count = static_cast<int>(col->step_ids.size());
            int stack_h = 0;
            int shown_n = 0;
            for (const std::string &id : col->step_ids) {
                if (!ShouldShowStep(id)) {
                    continue;
                }
                stack_h += col->measures.at(id).size.y;
                shown_n++;
            }
            if (shown_n == 0) {
                stack_h = kHubColW;
            } else if (shown_n > 1) {
                stack_h += (shown_n - 1) * kBranchGap;
            }
            int y = base_y + (row_h - stack_h) / 2;
            const int hide_y = base_y + (row_h - kHubColW) / 2;

            for (int i = 0; i < count; i++) {
                const std::string &id = col->step_ids[static_cast<size_t>(i)];
                const NodeMeasure &m = col->measures.at(id);
                const bool shown = ShouldShowStep(id);

                auto node = std::make_unique<sopgraph::StepNode>();
                node->id = id;
                node->step_id = id;
                node->seq = def.steps.at(id).seq;
                node->wrap_row = col->wrap_row;
                node->wrap_col = col->wrap_col;
                node->pos = sopgraph::GraphPoint(col->x, shown ? y : hide_y);
                node->size = sopgraph::GraphSize(m.size.x, m.size.y);
                node->title_text = std::string(m.title_text.utf8_string());
                node->show_check = m.show_check;
                node->show_error = m.show_error;
                node->has_input_variables = m.has_input_variables;
                node->included = engine_->is_included(id);
                node->on_active_path = path_index.count(id) > 0;
                node->started = engine_->is_started(id);
                node->is_current = node->on_active_path && path_index[id] == engine_->current_index();
                node->selected = id == selected_step_id_;
                node->hidden = !ShouldShowStep(id) ||
                               (design_mode_ && hidden_step_ids_.count(id) > 0);
                if (node->on_active_path) {
                    node->path_index = path_index[id];
                }
                model_.add_step(std::move(node));

                /* View-filtered stand-ins share the cell; only shown cards stack. */
                if (ShouldShowStep(id)) {
                    y += m.size.y + kBranchGap;
                }
            }
        }

        RefreshNodeCaches();
        std::map<std::string, SopGraphNode *> node_by_id;
        for (auto *node : steps_) {
            node_by_id[node->step_id] = node;
        }

        int row_top = INT_MAX;
        int row_bottom = INT_MIN;
        for (FlowCol *col : cols) {
            if (col->kind == FlowKind::Hub) {
                row_top = std::min(row_top, col->box.GetTop());
                row_bottom = std::max(row_bottom, col->box.GetBottom());
                continue;
            }
            col->nodes.clear();
            for (const std::string &id : col->step_ids) {
                if (!ShouldShowStep(id)) {
                    continue; /* hide-feed only; box from visible cards */
                }
                const auto it = node_by_id.find(id);
                if (it != node_by_id.end()) {
                    col->nodes.push_back(it->second);
                }
            }
            if (col->nodes.empty()) {
                /* All view-filtered: compact cell for apply_hidden Placeholder. */
                const int y = base_y + (row_h - kHubColW) / 2;
                col->box = wxRect(col->x, y, kHubColW, kHubColW);
                col->port_left = wxPoint(col->box.GetLeft(), y + kHubColW / 2);
                col->port_right = wxPoint(col->box.GetRight(), y + kHubColW / 2);
                row_top = std::min(row_top, col->box.GetTop());
                row_bottom = std::max(row_bottom, col->box.GetBottom());
                continue;
            }
            int left = col->nodes.front()->pos.x;
            int top = col->nodes.front()->pos.y;
            int right = left + col->nodes.front()->size.x;
            int bottom = top + col->nodes.front()->size.y;
            for (const SopGraphNode *n : col->nodes) {
                left = std::min(left, n->pos.x);
                top = std::min(top, n->pos.y);
                right = std::max(right, n->pos.x + n->size.x);
                bottom = std::max(bottom, n->pos.y + n->size.y);
            }
            col->box = wxRect(left - kColBoxPad, top - kColBoxPad, (right - left) + 2 * kColBoxPad,
                              (bottom - top) + 2 * kColBoxPad);
            col->port_left = wxPoint(col->box.GetLeft(), col->box.GetTop() + col->box.GetHeight() / 2);
            col->port_right = wxPoint(col->box.GetRight(), col->box.GetTop() + col->box.GetHeight() / 2);
            row_top = std::min(row_top, col->box.GetTop());
            row_bottom = std::max(row_bottom, col->box.GetBottom());
        }
        if (row_top > row_bottom) {
            row_top = base_y;
            row_bottom = base_y + row_h;
        }
        y_cursor = row_bottom + kRowGap;
    }

    RefreshNodeCaches();

    /* Align multi-parent hub Y to mid of its parent stack. */
    for (FlowCol &col : columns) {
        if (col.kind != FlowKind::Hub) {
            continue;
        }
        FlowCol *prev = nullptr;
        for (FlowCol &c : columns) {
            if (c.flow_index == col.flow_index - 1) {
                prev = &c;
                break;
            }
        }
        if (prev && !prev->nodes.empty()) {
            const int mid_y = prev->box.GetTop() + prev->box.GetHeight() / 2;
            for (auto *j : joins_) {
                if (j->id == col.hub_id) {
                    j->pos.y = mid_y - j->size.y / 2;
                    col.port_left.y = mid_y;
                    col.port_right.y = mid_y;
                    break;
                }
            }
        }
    }

    ApplyDesignPositions();
    FinalizeGraphTopology();
    UpdateGraphExtents();
}


wxPoint SopGraphCanvas::ScreenToGraph(const wxPoint &screen) const {
    const double x = (screen.x - pan_.x) / zoom_;
    const double y = (screen.y - pan_.y) / zoom_;
    return wxPoint(static_cast<int>(x), static_cast<int>(y));
}

int SopGraphCanvas::HitTestNode(const wxPoint &graph_pt) const {
    for (int i = static_cast<int>(steps_.size()) - 1; i >= 0; i--) {
        const SopGraphNode &n = *steps_[static_cast<size_t>(i)];
        if (n.hidden) {
            continue;
        }
        wxRect r(n.pos.x - kHitPad, n.pos.y - kHitPad, n.size.x + kHitPad * 2, n.size.y + kHitPad * 2);
        if (r.Contains(graph_pt)) {
            return i;
        }
    }
    return -1;
}

int SopGraphCanvas::HitTestNodeStateIcon(const wxPoint &graph_pt) const {
    for (int i = static_cast<int>(steps_.size()) - 1; i >= 0; i--) {
        const SopGraphNode &n = *steps_[static_cast<size_t>(i)];
        if (n.hidden) {
            continue;
        }
        if (NodeStateIconGraphRect(n).Contains(graph_pt)) {
            return i;
        }
    }
    return -1;
}

int SopGraphCanvas::HitTestJoin(const wxPoint &graph_pt) const {
    for (int i = static_cast<int>(joins_.size()) - 1; i >= 0; i--) {
        const SopGraphJoin &j = *joins_[static_cast<size_t>(i)];
        wxRect r(j.pos.x - kHitPad, j.pos.y - kHitPad, j.size.x + kHitPad * 2, j.size.y + kHitPad * 2);
        if (r.Contains(graph_pt)) {
            return i;
        }
    }
    return -1;
}

wxRect SopGraphCanvas::NodeScreenRect(const SopGraphNode &node) const {
    const wxRect graph_rect(node.pos.x, node.pos.y, node.size.x, node.size.y);
    return wxRect(pan_.x + static_cast<int>(graph_rect.x * zoom_) - kHitPad,
                  pan_.y + static_cast<int>(graph_rect.y * zoom_) - kHitPad,
                  static_cast<int>(graph_rect.width * zoom_) + kHitPad * 2 + 2,
                  static_cast<int>(graph_rect.height * zoom_) + kHitPad * 2 + 2);
}

wxRect SopGraphCanvas::JoinScreenRect(const SopGraphJoin &join) const {
    const wxRect graph_rect(join.pos.x, join.pos.y, join.size.x, join.size.y);
    return wxRect(pan_.x + static_cast<int>(graph_rect.x * zoom_) - kHitPad,
                  pan_.y + static_cast<int>(graph_rect.y * zoom_) - kHitPad,
                  static_cast<int>(graph_rect.width * zoom_) + kHitPad * 2 + 2,
                  static_cast<int>(graph_rect.height * zoom_) + kHitPad * 2 + 2);
}

void SopGraphCanvas::UpdateHover(int node_index) {
    if (hover_node_ == node_index) {
        return;
    }
    if (hover_node_ >= 0 && hover_node_ < static_cast<int>(steps_.size())) {
        RefreshRect(NodeScreenRect(*steps_[static_cast<size_t>(hover_node_)]), false);
    }
    hover_node_ = node_index;
    for (size_t i = 0; i < steps_.size(); i++) {
        steps_[i]->hovered = static_cast<int>(i) == hover_node_;
    }
    if (hover_node_ >= 0 && hover_node_ < static_cast<int>(steps_.size())) {
        RefreshRect(NodeScreenRect(*steps_[static_cast<size_t>(hover_node_)]), false);
    }
}

void SopGraphCanvas::UpdateJoinHover(int join_index) {
    if (hover_join_ == join_index) {
        return;
    }
    if (hover_join_ >= 0 && hover_join_ < static_cast<int>(joins_.size())) {
        RefreshRect(JoinScreenRect(*joins_[static_cast<size_t>(hover_join_)]), false);
    }
    hover_join_ = join_index;
    for (size_t i = 0; i < joins_.size(); i++) {
        joins_[i]->hovered = static_cast<int>(i) == hover_join_;
    }
    if (hover_join_ >= 0 && hover_join_ < static_cast<int>(joins_.size())) {
        RefreshRect(JoinScreenRect(*joins_[static_cast<size_t>(hover_join_)]), false);
    }
}

void SopGraphCanvas::DrawJoin(wxGraphicsContext *gc, const SopGraphJoin &join) const {
    const double cx = join.pos.x + join.size.x / 2.0;
    const double cy = join.pos.y + join.size.y / 2.0;
    /* Keep the disc clearly smaller than step nodes (hub column is already narrow). */
    const double r = std::max(3.0, std::min(join.size.x, join.size.y) * 0.38);
    wxColour col = join.on_active_path ? SopGraphAccentColour() : SopGraphForkColour();
    if (join.join_kind == SopJoinKind::Placeholder) {
        col = wxColour(90, 90, 100);
    } else if (join.join_kind == SopJoinKind::ShareReduced) {
        col = wxColour(120, 80, 160);
    } else if (join.join_kind == SopJoinKind::ConJoin) {
        col = wxColour(40, 130, 140);
    }
    gc->SetBrush(wxBrush(col));
    gc->SetPen(wxPen(join.selected || join.hovered ? SopGraphAccentColour() : col,
                     join.selected || join.hovered ? 2 : 1));
    gc->DrawEllipse(cx - r, cy - r, r * 2, r * 2);
}

void SopGraphCanvas::DrawNode(wxGraphicsContext *gc, const SopGraphNode &node) {
    if (node.hidden) {
        return;
    }

    const SopStep &step = engine_->definition().steps.at(node.step_id);
    const wxRect r(node.pos.x, node.pos.y, node.size.x, node.size.y);
    const SopGraphNodeStyle st = StyleForGraphNode(node, step);

    gc->SetBrush(wxBrush(st.fill));
    const wxPenStyle pen_style = st.border_dashed ? wxPENSTYLE_LONG_DASH : wxPENSTYLE_SOLID;
    gc->SetPen(wxPen(st.border, st.border_w, pen_style));
    gc->DrawRoundedRectangle(r.x, r.y, r.width, r.height, 12.0);

    wxBitmap icon = RoleBitmap(step, wxSize(18, 18));
    gc->DrawBitmap(icon, r.x + 8, r.y + kPadY, 18, 18);

    wxFont font = NodeFont(GetFont());
    font.SetPointSize(std::max(6, static_cast<int>(std::lround(font.GetPointSize() / zoom_))));
    if (st.bold) {
        font.MakeBold();
    }
    gc->SetFont(font, st.text);

    gc->PushState();
    gc->Clip(r.x + 1.0, r.y + 1.0, r.width - 2.0, r.height - 2.0);

    wxArrayString lines = wxSplit(wxString::FromUTF8(node.title_text), '\n');
    double line_h = 0;
    gc->GetTextExtent("Ag", nullptr, &line_h);
    double ty = r.y + kPadY;
    for (size_t i = 0; i < lines.size(); i++) {
        const wxString &line = lines[i];
        gc->DrawText(line, r.x + kTextLeft, ty);
        ty += line_h;
    }
    gc->PopState();

    DrawNodeKindBadge(gc, r, node.has_input_variables);
    DrawNodeStateIcon(gc, r, NodeStateIconFor(node));
}

void SopGraphCanvas::DrawEdge(wxGraphicsContext *gc, const SopGraphEdge &edge) const {
    if (edge.points.size() < 2) {
        return;
    }

    /* Light edges on the active path, or touching the selected node / join /
     * options group merge ports. */
    bool lit = edge.on_active_path;
    if (!selected_step_id_.empty()) {
        if (edge.from_id == selected_step_id_ || edge.to_id == selected_step_id_) {
            lit = true;
        } else {
            const SopGraphNode *sel = nullptr;
            for (const auto *s : steps_) {
                if (s && s->step_id == selected_step_id_) {
                    sel = s;
                    break;
                }
            }
            if (sel) {
                const std::string ml = "merge:" + std::to_string(sel->seq) + ":L";
                const std::string mr = "merge:" + std::to_string(sel->seq) + ":R";
                if (edge.from_id == ml || edge.to_id == ml || edge.from_id == mr || edge.to_id == mr) {
                    lit = true;
                }
            }
        }
    }
    if (!selected_join_id_.empty() &&
        (edge.from_id == selected_join_id_ || edge.to_id == selected_join_id_)) {
        lit = true;
    }
    const wxColour col = lit ? SopGraphAccentColour() : SopGraphForkColour();
    const double pen_w = (lit ? kEdgePenActive : kEdgePenFork) / zoom_;
    const wxPenStyle style = lit ? wxPENSTYLE_SOLID : wxPENSTYLE_SHORT_DASH;
    gc->SetPen(wxPen(col, std::max(1, static_cast<int>(std::lround(pen_w))), style));

    std::vector<wxPoint> wpts;
    wpts.reserve(edge.points.size());
    for (const auto &gp : edge.points) {
        wpts.emplace_back(gp.x, gp.y);
    }
    const double corner_r = kRouteCornerGraph / zoom_;
    StrokeRoundedPath(gc, wpts, corner_r);

    if (!edge.show_arrow || wpts.size() < 2) {
        return;
    }

    const wxPoint &entry = wpts.back();
    const wxPoint &before = wpts[wpts.size() - 2];
    const double dx = entry.x - before.x;
    const double dy = entry.y - before.y;
    const double len = std::hypot(dx, dy);
    if (len < 0.5) {
        return;
    }

    const double head = kArrowHeadActive / zoom_;
    DrawArrowHead(gc, entry.x, entry.y, dx / len, dy / len, head, col);
}

void SopGraphCanvas::OnPaint(wxPaintEvent &) {
    wxAutoBufferedPaintDC dc(this);
    const wxSize client = GetClientSize();
    if (client.x <= 0 || client.y <= 0) {
        return;
    }

    dc.SetBackground(wxBrush(SopGraphBgColour()));
    dc.Clear();
    /* Hard clip: nothing may paint outside this canvas client rect. */
    dc.DestroyClippingRegion();
    dc.SetClippingRegion(0, 0, client.x, client.y);

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc) {
        return;
    }

    gc->Translate(pan_.x, pan_.y);
    gc->Scale(zoom_, zoom_);
    /* Do not gc->Clip in graph space: with Cairo, clipping a long Z-wrap
     * polyline drops later legs (horizontal bus shows; left fold into the
     * target does not). DC client clip above is enough. */

    for (const SopGraphEdge &edge : model_.edges()) {
        if (!edge.on_active_path) {
            DrawEdge(gc.get(), edge);
        }
    }
    for (const SopGraphEdge &edge : model_.edges()) {
        if (edge.on_active_path) {
            DrawEdge(gc.get(), edge);
        }
    }

    for (const SopGraphJoin *join : joins_) {
        if (join) DrawJoin(gc.get(), *join);
    }

    for (const SopGraphNode *node : steps_) {
        if (node) DrawNode(gc.get(), *node);
    }
}


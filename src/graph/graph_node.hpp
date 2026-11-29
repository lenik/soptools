/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef GRAPH_GRAPH_NODE_HPP
#define GRAPH_GRAPH_NODE_HPP

#include "graph/graph_geom.hpp"

#include <memory>
#include <string>
#include <vector>

namespace sopgraph {

enum class NodeKind { Step = 1, Join = 2 };

enum class JoinKind {
    MultiParent = 1,
    Placeholder = 2,
    ShareReduced = 3,
    ConJoin = 4,
};

class GraphNode {
public:
    std::string id;
    GraphPoint pos;
    GraphSize size{96, 44};
    std::vector<std::string> parent_ids;
    std::vector<std::string> child_ids;
    bool on_active_path = false;
    bool selected = false;
    bool hovered = false;

    virtual ~GraphNode() = default;
    virtual NodeKind node_kind() const = 0;
    virtual GraphNode *clone() const = 0;

    GraphPoint left_port() const { return port_left(pos, size); }
    GraphPoint right_port() const { return port_right(pos, size); }
    GraphPoint top_port() const { return port_top(pos, size); }
    GraphPoint bottom_port() const { return port_bottom(pos, size); }
    GraphRect bounds() const { return GraphRect(pos, size); }
    GraphRect hit_bounds(int pad = kHitPad) const {
        return GraphRect(pos.x - pad, pos.y - pad, size.x + pad * 2, size.y + pad * 2);
    }
    bool hit_test(GraphPoint p, int pad = kHitPad) const { return hit_bounds(pad).contains(p); }
};

class StepNode : public GraphNode {
public:
    std::string step_id; /* same as id for steps */
    int seq = 0;
    int wrap_row = 0;
    int wrap_col = 0;
    std::string title_text;
    bool included = true;
    bool started = false;
    bool is_current = false;
    bool hidden = false;
    bool show_check = false;
    bool show_error = false;
    bool has_input_variables = false;
    size_t path_index = 0;

    NodeKind node_kind() const override { return NodeKind::Step; }
    GraphNode *clone() const override { return new StepNode(*this); }
};

class JoinNode : public GraphNode {
public:
    JoinKind join_kind = JoinKind::MultiParent;
    std::vector<std::string> member_ids;
    std::string title_text;
    /* Absorbed joins kept for structure; Reveal flattens via clear-hide + rebuild. */
    std::vector<std::unique_ptr<JoinNode>> inner;

    JoinNode() { size = GraphSize(kHubColW, kHubColW); }

    NodeKind node_kind() const override { return NodeKind::Join; }
    GraphNode *clone() const override;

    bool is_join() const { return true; }
    static const char *kind_label(JoinKind k);
};

inline StepNode *as_step(GraphNode *n) {
    return n && n->node_kind() == NodeKind::Step ? static_cast<StepNode *>(n) : nullptr;
}
inline const StepNode *as_step(const GraphNode *n) {
    return n && n->node_kind() == NodeKind::Step ? static_cast<const StepNode *>(n) : nullptr;
}
inline JoinNode *as_join(GraphNode *n) {
    return n && n->node_kind() == NodeKind::Join ? static_cast<JoinNode *>(n) : nullptr;
}
inline const JoinNode *as_join(const GraphNode *n) {
    return n && n->node_kind() == NodeKind::Join ? static_cast<const JoinNode *>(n) : nullptr;
}

} /* namespace sopgraph */

#endif /* GRAPH_GRAPH_NODE_HPP */

/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "graph/graph_node.hpp"

namespace sopgraph {

GraphNode *JoinNode::clone() const {
    auto *j = new JoinNode();
    j->id = id;
    j->pos = pos;
    j->size = size;
    j->parent_ids = parent_ids;
    j->child_ids = child_ids;
    j->on_active_path = on_active_path;
    j->selected = selected;
    j->hovered = hovered;
    j->join_kind = join_kind;
    j->member_ids = member_ids;
    j->title_text = title_text;
    for (const auto &in : inner) {
        if (in) {
            j->inner.emplace_back(static_cast<JoinNode *>(in->clone()));
        }
    }
    return j;
}

const char *JoinNode::kind_label(JoinKind k) {
    switch (k) {
    case JoinKind::MultiParent:
        return "Multi-parent join";
    case JoinKind::Placeholder:
        return "Placeholder join";
    case JoinKind::ShareReduced:
        return "Share-reduced join";
    case JoinKind::ConJoin:
        return "Con-join";
    }
    return "Joining node";
}

} /* namespace sopgraph */

/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef GRAPH_GRAPH_EDGE_HPP
#define GRAPH_GRAPH_EDGE_HPP

#include "graph/graph_geom.hpp"

#include <string>
#include <vector>

namespace sopgraph {

struct GraphEdge {
    std::string from_id;
    std::string to_id;
    bool on_active_path = false;
    bool is_fork = false; /* dashed / inactive style */
    bool show_arrow = false;
    std::vector<GraphPoint> points;

    /* Dedup key for wiring: one edge per (from, to). */
    std::string key() const { return from_id + "->" + to_id; }
};

} /* namespace sopgraph */

#endif /* GRAPH_GRAPH_EDGE_HPP */

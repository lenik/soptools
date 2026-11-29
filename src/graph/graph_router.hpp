/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef GRAPH_GRAPH_ROUTER_HPP
#define GRAPH_GRAPH_ROUTER_HPP

#include "graph/graph_edge.hpp"
#include "graph/graph_geom.hpp"

#include <vector>

namespace sopgraph {

bool is_zwrap_to_next_row(GraphPoint from_pos, GraphSize from_size, GraphPoint to_pos, GraphSize to_size);

std::vector<GraphPoint> route_between_ports(GraphPoint from_right, GraphPoint to_left);
std::vector<GraphPoint> route_wrap_to_next_row(GraphPoint from_right, GraphPoint to_left, int row_right_x,
                                              int next_row_left_x, int gutter_y);
std::vector<GraphPoint> route_port_to_port(GraphPoint from, PortSide from_side, GraphPoint to, PortSide to_side);
std::vector<GraphPoint> route_node_to_node(GraphPoint from_pos, GraphSize from_size, GraphPoint to_pos,
                                          GraphSize to_size);
std::vector<GraphPoint> route_point_to_node(GraphPoint from, GraphPoint to_pos, GraphSize to_size);
std::vector<GraphPoint> route_node_to_point(GraphPoint from_pos, GraphSize from_size, GraphPoint to);
std::vector<GraphPoint> route_hub_to_port(GraphPoint hub, GraphPoint port, bool hub_is_start);

bool parse_zwrap_edge(const std::vector<GraphPoint> &pts, GraphPoint *from_right, GraphPoint *to_left, int *x_out,
                      int *gutter_y, int *x_in);
std::vector<GraphPoint> build_zwrap_edge(GraphPoint from_right, GraphPoint to_left, int x_out, int gutter_y,
                                        int x_in);

/* Coalesce Z-wrap edges that share parent (start) or child (end) onto one bus. */
void coalesce_zwrap_buses(std::vector<GraphEdge> &edges);

} /* namespace sopgraph */

#endif /* GRAPH_GRAPH_ROUTER_HPP */

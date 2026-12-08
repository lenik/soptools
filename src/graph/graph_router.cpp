/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "graph/graph_router.hpp"

#include <climits>
#include <map>

namespace sopgraph {

static GraphPoint port_out_stub(GraphPoint port, PortSide side) {
    switch (side) {
    case PortSide::Left:
        return {port.x - kRouteStub, port.y};
    case PortSide::Right:
        return {port.x + kRouteStub, port.y};
    case PortSide::Top:
        return {port.x, port.y - kRouteStub};
    case PortSide::Bottom:
        return {port.x, port.y + kRouteStub};
    }
    return port;
}

bool is_zwrap_to_next_row(GraphPoint from_pos, GraphSize from_size, GraphPoint to_pos, GraphSize to_size) {
    const int from_bottom = from_pos.y + from_size.y;
    if (to_pos.y < from_bottom + kBranchGap * 2) {
        return false;
    }
    /* Row wrap only when the target sits to the left — otherwise prefer a
     * straight vertical / orthogonal Bottom→Top (or Right→Left) route. */
    const int from_cx = from_pos.x + from_size.x / 2;
    const int to_cx = to_pos.x + to_size.x / 2;
    return to_cx < from_cx;
}

std::vector<GraphPoint> route_between_ports(GraphPoint from_right, GraphPoint to_left) {
    std::vector<GraphPoint> pts;
    pts.push_back(from_right);
    if (from_right.y == to_left.y) {
        pts.push_back(to_left);
        dedupe_points(pts);
        return pts;
    }
    const int x_stub = from_right.x + kRouteStub;
    pts.emplace_back(x_stub, from_right.y);
    pts.emplace_back(x_stub, to_left.y);
    pts.push_back(to_left);
    dedupe_points(pts);
    return pts;
}

std::vector<GraphPoint> route_wrap_to_next_row(GraphPoint from_right, GraphPoint to_left, int row_right_x,
                                              int next_row_left_x, int gutter_y) {
    /* Keep folds beside the endpoints (short stubs only). Extending to
     * row_right+gutter / next_row_left-gutter made Z-wrap legs wider than the
     * node bbox; pan that shows the row then clips the far fold so the bus
     * looks truncated. (row_right_x / next_row_left_x kept for call-site API.) */
    (void)row_right_x;
    (void)next_row_left_x;
    int x_out = from_right.x + kRouteStub;
    int x_in = to_left.x - kRouteStub;
    if (x_in >= x_out) {
        /* Degenerate / nearly stacked: still force a small Z. */
        const int mid = (from_right.x + to_left.x) / 2;
        x_out = std::max(from_right.x + kRouteStub, mid + kRouteStub);
        x_in = std::min(to_left.x - kRouteStub, mid - kRouteStub);
    }
    if (x_in >= to_left.x) {
        x_in = to_left.x - 1;
    }
    if (x_out <= from_right.x) {
        x_out = from_right.x + 1;
    }
    std::vector<GraphPoint> pts;
    pts.push_back(from_right);
    pts.emplace_back(x_out, from_right.y);
    pts.emplace_back(x_out, gutter_y);
    pts.emplace_back(x_in, gutter_y);
    pts.emplace_back(x_in, to_left.y);
    pts.push_back(to_left);
    dedupe_points(pts);
    return pts;
}

std::vector<GraphPoint> route_port_to_port(GraphPoint from, PortSide from_side, GraphPoint to, PortSide to_side) {
    std::vector<GraphPoint> pts;
    const GraphPoint a = port_out_stub(from, from_side);
    const GraphPoint b = port_out_stub(to, to_side);
    pts.push_back(from);
    pts.push_back(a);
    if (a.x == b.x || a.y == b.y) {
        pts.push_back(b);
    } else if ((from_side == PortSide::Left || from_side == PortSide::Right) &&
               (to_side == PortSide::Left || to_side == PortSide::Right)) {
        pts.emplace_back(a.x, b.y);
        pts.push_back(b);
    } else if ((from_side == PortSide::Top || from_side == PortSide::Bottom) &&
               (to_side == PortSide::Top || to_side == PortSide::Bottom)) {
        pts.emplace_back(b.x, a.y);
        pts.push_back(b);
    } else if (from_side == PortSide::Left || from_side == PortSide::Right) {
        pts.emplace_back(a.x, b.y);
        pts.push_back(b);
    } else {
        pts.emplace_back(b.x, a.y);
        pts.push_back(b);
    }
    pts.push_back(to);
    dedupe_points(pts);
    return pts;
}

static void choose_node_ports(GraphPoint from_pos, GraphSize from_size, GraphPoint to_pos, GraphSize to_size,
                              PortSide &from_side, PortSide &to_side) {
    const int from_cx = from_pos.x + from_size.x / 2;
    const int from_cy = from_pos.y + from_size.y / 2;
    const int to_cx = to_pos.x + to_size.x / 2;
    const int to_cy = to_pos.y + to_size.y / 2;
    const int dx = to_cx - from_cx;
    const int dy = to_cy - from_cy;
    if (std::abs(dx) >= std::abs(dy)) {
        if (dx >= 0) {
            from_side = PortSide::Right;
            to_side = PortSide::Left;
        } else {
            from_side = PortSide::Left;
            to_side = PortSide::Right;
        }
    } else if (dy >= 0) {
        from_side = PortSide::Bottom;
        to_side = PortSide::Top;
    } else {
        from_side = PortSide::Top;
        to_side = PortSide::Bottom;
    }
}

std::vector<GraphPoint> route_node_to_node(GraphPoint from_pos, GraphSize from_size, GraphPoint to_pos,
                                          GraphSize to_size) {
    if (is_zwrap_to_next_row(from_pos, from_size, to_pos, to_size)) {
        const GraphPoint from = port_right(from_pos, from_size);
        const GraphPoint to = port_left(to_pos, to_size);
        const int gutter_y = (from_pos.y + from_size.y + to_pos.y) / 2;
        return route_wrap_to_next_row(from, to, from_pos.x + from_size.x, to_pos.x, gutter_y);
    }
    PortSide from_side = PortSide::Right;
    PortSide to_side = PortSide::Left;
    choose_node_ports(from_pos, from_size, to_pos, to_size, from_side, to_side);
    return route_port_to_port(port_point(from_pos, from_size, from_side), from_side,
                             port_point(to_pos, to_size, to_side), to_side);
}

std::vector<GraphPoint> route_point_to_node(GraphPoint from, GraphPoint to_pos, GraphSize to_size) {
    const int to_cx = to_pos.x + to_size.x / 2;
    const int to_cy = to_pos.y + to_size.y / 2;
    const int dx = to_cx - from.x;
    const int dy = to_cy - from.y;
    /* Point → next-row node: Z-wrap only when heading left onto the next row. */
    if (to_pos.y >= from.y + kBranchGap * 2 && to_cx < from.x) {
        const GraphPoint to = port_left(to_pos, to_size);
        const int gutter_y = (from.y + to_pos.y) / 2;
        return route_wrap_to_next_row(from, to, from.x, to_pos.x, gutter_y);
    }
    PortSide to_side;
    if (std::abs(dx) >= std::abs(dy)) {
        to_side = dx >= 0 ? PortSide::Left : PortSide::Right;
    } else {
        to_side = dy >= 0 ? PortSide::Top : PortSide::Bottom;
    }
    const PortSide from_side = (std::abs(dx) >= std::abs(dy)) ? (dx >= 0 ? PortSide::Right : PortSide::Left)
                                                              : (dy >= 0 ? PortSide::Bottom : PortSide::Top);
    return route_port_to_port(from, from_side, port_point(to_pos, to_size, to_side), to_side);
}

std::vector<GraphPoint> route_node_to_point(GraphPoint from_pos, GraphSize from_size, GraphPoint to) {
    const int from_cx = from_pos.x + from_size.x / 2;
    const int from_cy = from_pos.y + from_size.y / 2;
    const int dx = to.x - from_cx;
    const int dy = to.y - from_cy;
    /* Parent → merge/fork on next row: full 5-fold Z from parent right into the
     * left fork point (not a short Bottom/L that collapses to 3 bends). */
    if (to.y >= from_pos.y + from_size.y + kBranchGap * 2 && to.x < from_cx) {
        const GraphPoint from = port_right(from_pos, from_size);
        const int gutter_y = (from_pos.y + from_size.y + to.y) / 2;
        return route_wrap_to_next_row(from, to, from_pos.x + from_size.x, to.x, gutter_y);
    }
    PortSide from_side;
    if (std::abs(dx) >= std::abs(dy)) {
        from_side = dx >= 0 ? PortSide::Right : PortSide::Left;
    } else {
        from_side = dy >= 0 ? PortSide::Bottom : PortSide::Top;
    }
    const PortSide to_side =
        (std::abs(dx) >= std::abs(dy)) ? (dx >= 0 ? PortSide::Left : PortSide::Right)
                                      : (dy >= 0 ? PortSide::Top : PortSide::Bottom);
    return route_port_to_port(port_point(from_pos, from_size, from_side), from_side, to, to_side);
}

std::vector<GraphPoint> route_hub_to_port(GraphPoint hub, GraphPoint port, bool hub_is_start) {
    std::vector<GraphPoint> pts;
    if (hub_is_start) {
        pts.push_back(hub);
        if (hub.y != port.y) {
            pts.emplace_back(hub.x, port.y);
        }
        pts.push_back(port);
    } else {
        pts.push_back(port);
        if (port.y != hub.y) {
            pts.emplace_back(hub.x, port.y);
        }
        pts.push_back(hub);
    }
    dedupe_points(pts);
    return pts;
}

bool parse_zwrap_edge(const std::vector<GraphPoint> &pts, GraphPoint *from_right, GraphPoint *to_left, int *x_out,
                      int *gutter_y, int *x_in) {
    if (pts.size() < 6 || !from_right || !to_left || !x_out || !gutter_y || !x_in) {
        return false;
    }
    const GraphPoint &a = pts.front();
    const GraphPoint &b = pts.back();
    if (b.y <= a.y || b.x >= a.x) {
        return false;
    }
    int bus_i = -1;
    int best_w = 0;
    for (size_t i = 1; i + 1 < pts.size(); i++) {
        if (pts[i].y == pts[i + 1].y) {
            const int w = std::abs(pts[i].x - pts[i + 1].x);
            if (w > best_w) {
                best_w = w;
                bus_i = static_cast<int>(i);
            }
        }
    }
    if (bus_i < 0 || best_w < kWrapGutter) {
        return false;
    }
    *from_right = a;
    *to_left = b;
    *gutter_y = pts[static_cast<size_t>(bus_i)].y;
    *x_out = std::max(pts[static_cast<size_t>(bus_i)].x, pts[static_cast<size_t>(bus_i) + 1].x);
    *x_in = std::min(pts[static_cast<size_t>(bus_i)].x, pts[static_cast<size_t>(bus_i) + 1].x);
    return true;
}

std::vector<GraphPoint> build_zwrap_edge(GraphPoint from_right, GraphPoint to_left, int x_out, int gutter_y,
                                        int x_in) {
    std::vector<GraphPoint> pts;
    pts.push_back(from_right);
    pts.emplace_back(x_out, from_right.y);
    pts.emplace_back(x_out, gutter_y);
    pts.emplace_back(x_in, gutter_y);
    pts.emplace_back(x_in, to_left.y);
    pts.push_back(to_left);
    dedupe_points(pts);
    return pts;
}

void coalesce_zwrap_buses(std::vector<GraphEdge> &edges) {
    struct ZEdge {
        size_t idx = 0;
        std::string from_id;
        std::string to_id;
        GraphPoint from;
        GraphPoint to;
        int x_out = 0;
        int gutter_y = 0;
        int x_in = 0;
    };
    std::vector<ZEdge> zwaps;
    for (size_t i = 0; i < edges.size(); i++) {
        ZEdge z;
        if (!parse_zwrap_edge(edges[i].points, &z.from, &z.to, &z.x_out, &z.gutter_y, &z.x_in)) {
            continue;
        }
        z.idx = i;
        z.from_id = edges[i].from_id;
        z.to_id = edges[i].to_id;
        zwaps.push_back(z);
    }
    if (zwaps.size() < 2) {
        return;
    }
    auto near = [](GraphPoint a, GraphPoint b) {
        return std::abs(a.x - b.x) <= 6 && std::abs(a.y - b.y) <= 6;
    };
    auto linked = [&](const ZEdge &a, const ZEdge &b) {
        return a.from_id == b.from_id || a.to_id == b.to_id || near(a.from, b.from) || near(a.to, b.to);
    };
    std::vector<int> group(zwaps.size(), -1);
    int ngroups = 0;
    for (size_t i = 0; i < zwaps.size(); i++) {
        if (group[i] >= 0) {
            continue;
        }
        group[i] = ngroups++;
        for (size_t j = i + 1; j < zwaps.size(); j++) {
            if (group[j] >= 0) {
                continue;
            }
            if (linked(zwaps[i], zwaps[j])) {
                group[j] = group[i];
            }
        }
    }
    bool merged = true;
    while (merged) {
        merged = false;
        for (size_t i = 0; i < zwaps.size(); i++) {
            for (size_t j = i + 1; j < zwaps.size(); j++) {
                if (group[i] == group[j]) {
                    continue;
                }
                if (linked(zwaps[i], zwaps[j])) {
                    const int a = group[i];
                    const int b = group[j];
                    for (int &g : group) {
                        if (g == b) {
                            g = a;
                        }
                    }
                    merged = true;
                }
            }
        }
    }
    std::map<int, std::vector<size_t>> by_group;
    for (size_t i = 0; i < zwaps.size(); i++) {
        by_group[group[i]].push_back(i);
    }
    for (const auto &kv : by_group) {
        if (kv.second.size() < 2) {
            continue;
        }
        bool same_parent = true;
        bool same_child = true;
        for (size_t a = 0; a < kv.second.size(); a++) {
            for (size_t b = a + 1; b < kv.second.size(); b++) {
                const ZEdge &ea = zwaps[kv.second[a]];
                const ZEdge &eb = zwaps[kv.second[b]];
                if (ea.from_id != eb.from_id && !near(ea.from, eb.from)) {
                    same_parent = false;
                }
                if (ea.to_id != eb.to_id && !near(ea.to, eb.to)) {
                    same_child = false;
                }
            }
        }
        int bus_y = 0;
        int shared_x_out = INT_MIN;
        int shared_x_in = INT_MAX;
        int parent_right_x = INT_MIN;
        for (size_t zi : kv.second) {
            bus_y += zwaps[zi].gutter_y;
            shared_x_out = std::max(shared_x_out, zwaps[zi].x_out);
            shared_x_in = std::min(shared_x_in, zwaps[zi].x_in);
            /* Keep fork left of every child left-port (short stub only). */
            shared_x_in = std::min(shared_x_in, zwaps[zi].to.x - kRouteStub);
            parent_right_x = std::max(parent_right_x, zwaps[zi].from.x);
        }
        bus_y /= static_cast<int>(kv.second.size());
        /* Ensure a real right stub so the Z stays 5-fold (not collapsed). */
        shared_x_out = std::max(shared_x_out, parent_right_x + kRouteStub);
        if (shared_x_in >= shared_x_out) {
            shared_x_in = shared_x_out - kRouteStub * 2;
        }
        for (size_t zi : kv.second) {
            ZEdge &z = zwaps[zi];
            /* same parent → many children: exit parent-right on shared x_out,
             * ride the bus to a shared left fork (x_in), then split vertically.
             * same child ← many parents: share x_in (merge); keep per-parent x_out. */
            int x_out = same_parent ? shared_x_out : std::max(z.x_out, z.from.x + kRouteStub);
            int x_in = (same_parent || same_child) ? shared_x_in : z.x_in;
            if (x_in >= x_out) {
                x_in = x_out - kWrapGutter;
            }
            /* Pin start to parent right (same y as recorded from-port). */
            GraphPoint from_right = z.from;
            if (same_parent) {
                from_right.x = parent_right_x;
            }
            edges[z.idx].points = build_zwrap_edge(from_right, z.to, x_out, bus_y, x_in);
        }
        /* Shared bus: if every child edge is inactive, keep them all dashed gray. */
        if (same_parent) {
            bool any_child_lit = false;
            for (size_t zi : kv.second) {
                if (edges[zwaps[zi].idx].on_active_path) {
                    any_child_lit = true;
                    break;
                }
            }
            if (!any_child_lit) {
                for (size_t zi : kv.second) {
                    edges[zwaps[zi].idx].on_active_path = false;
                    edges[zwaps[zi].idx].is_fork = true;
                }
            }
        }
    }
}

} /* namespace sopgraph */

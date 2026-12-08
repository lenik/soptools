/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef GRAPH_GRAPH_GEOM_HPP
#define GRAPH_GRAPH_GEOM_HPP

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace sopgraph {

struct GraphPoint {
    int x = 0;
    int y = 0;
    GraphPoint() = default;
    GraphPoint(int x_, int y_) : x(x_), y(y_) {}
    bool operator==(const GraphPoint &o) const { return x == o.x && y == o.y; }
    bool operator!=(const GraphPoint &o) const { return !(*this == o); }
};

struct GraphSize {
    int x = 0; /* width */
    int y = 0; /* height */
    GraphSize() = default;
    GraphSize(int w_, int h_) : x(w_), y(h_) {}
};

struct GraphRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    GraphRect() = default;
    GraphRect(int x_, int y_, int w_, int h_) : x(x_), y(y_), w(w_), h(h_) {}
    GraphRect(GraphPoint p, GraphSize s) : x(p.x), y(p.y), w(s.x), h(s.y) {}
    bool contains(GraphPoint p) const {
        return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h;
    }
    int right() const { return x + w; }
    int bottom() const { return y + h; }
    GraphPoint center() const { return {x + w / 2, y + h / 2}; }
};

enum class PortSide { Left, Right, Top, Bottom };

constexpr int kRouteStub = 10;
constexpr int kWrapGutter = 28;
constexpr int kBranchGap = 20;
constexpr int kHubColW = 12;
constexpr int kHubGap = 24;
constexpr int kColBoxPad = 12;
constexpr int kHitPad = 4;

inline GraphPoint port_left(GraphPoint pos, GraphSize size) {
    return {pos.x, pos.y + size.y / 2};
}
inline GraphPoint port_right(GraphPoint pos, GraphSize size) {
    return {pos.x + size.x, pos.y + size.y / 2};
}
inline GraphPoint port_top(GraphPoint pos, GraphSize size) {
    return {pos.x + size.x / 2, pos.y};
}
inline GraphPoint port_bottom(GraphPoint pos, GraphSize size) {
    return {pos.x + size.x / 2, pos.y + size.y};
}
inline GraphPoint port_point(GraphPoint pos, GraphSize size, PortSide side) {
    switch (side) {
    case PortSide::Left:
        return port_left(pos, size);
    case PortSide::Right:
        return port_right(pos, size);
    case PortSide::Top:
        return port_top(pos, size);
    case PortSide::Bottom:
        return port_bottom(pos, size);
    }
    return port_right(pos, size);
}

inline void dedupe_points(std::vector<GraphPoint> &pts) {
    std::vector<GraphPoint> out;
    for (const GraphPoint &p : pts) {
        if (out.empty() || out.back() != p) {
            out.push_back(p);
        }
    }
    pts.swap(out);
}

} /* namespace sopgraph */

#endif /* GRAPH_GRAPH_GEOM_HPP */

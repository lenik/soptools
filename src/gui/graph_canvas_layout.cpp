/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "gui/graph_canvas_layout.hpp"
#include "gui/graph_style.hpp"
#include "gui/theme.hpp"
#include "model/step_interact.hpp"

#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>

#include <algorithm>
#include <cmath>
#include <map>


wxBitmap RoleBitmap(const SopStep &step, const wxSize &size) {
    return role_icon(step, size);
}

wxString SimplifiedTitle(const SopStep &step) {
    return wxString::FromUTF8(humanize_name(step.name));
}

wxFont NodeFont(const wxFont &base) {
    wxFont font = base;
    font.SetPointSize(std::max(8, font.GetPointSize() - 1));
    return font;
}

wxString WrapTitle(wxDC &dc, const wxString &text, int max_text_w, int max_lines, int &line_count) {
    wxArrayString words = wxSplit(text, ' ');
    wxString out;
    wxString line;
    line_count = 0;
    for (size_t wi = 0; wi < words.size() && line_count < max_lines; wi++) {
        wxString trial = line.empty() ? words[wi] : line + " " + words[wi];
        if (dc.GetTextExtent(trial).x <= max_text_w) {
            line = trial;
            continue;
        }
        if (!line.empty()) {
            if (!out.empty()) {
                out += "\n";
            }
            out += line;
            line_count++;
            line = words[wi];
            continue;
        }
        wxString chunk;
        for (size_t ci = 0; ci < words[wi].length() && line_count < max_lines; ci++) {
            chunk += words[wi][ci];
            if (dc.GetTextExtent(chunk).x > max_text_w && chunk.length() > 1) {
                wxString emit = chunk.substr(0, chunk.length() - 1);
                if (!out.empty()) {
                    out += "\n";
                }
                out += emit;
                line_count++;
                chunk = words[wi][ci];
            }
        }
        line = chunk;
    }
    if (line_count < max_lines && !line.empty()) {
        if (!out.empty()) {
            out += "\n";
        }
        out += line;
        line_count++;
    }
    return out;
}

NodeMeasure MeasureNode(const SopStep &step, const std::string &step_id, SopEngine *engine, wxDC &dc) {
    NodeMeasure m;
    const wxFont font = NodeFont(dc.GetFont());
    dc.SetFont(font);
    m.show_check = step.is_action() && engine->is_complete(step_id);
    m.show_error = step.status == SopStepStatus::Error;
    m.has_input_variables = step_has_input_variables(step);
    /* Always reserve room for the bottom-right state icon. */
    const int suffix_w = kStatusW;
    const wxString raw = SimplifiedTitle(step);

    int max_text_w = kMaxNodeW - kTextLeft - suffix_w - kPadX;
    int line_count = 0;
    m.title_text = WrapTitle(dc, raw, max_text_w, 3, line_count);
    wxSize full = dc.GetMultiLineTextExtent(m.title_text);
    int w = kTextLeft + full.x + suffix_w + kPadX;
    w = std::clamp(w, kMinNodeW, kMaxNodeW);

    max_text_w = w - kTextLeft - suffix_w - kPadX;
    line_count = 0;
    m.title_text = WrapTitle(dc, raw, max_text_w, 3, line_count);
    full = dc.GetMultiLineTextExtent(m.title_text);
    int h = kPadY * 2 + std::max(full.y, 18);
    h = std::max(h, kMinNodeH);
    m.size = wxSize(std::min(w, kMaxNodeW), h);
    return m;
}

NodeStateIconKind NodeStateIconFor(const SopGraphNode &node) {
    if (node.show_error) {
        return NodeStateIconKind::Failed;
    }
    if (node.show_check) {
        return NodeStateIconKind::Succeeded;
    }
    if (!node.included) {
        return NodeStateIconKind::Disabled;
    }
    return NodeStateIconKind::Enabled;
}

wxRect NodeStateIconGraphRect(const SopGraphNode &node) {
    const int side = kStateIconHit;
    return wxRect(node.pos.x + node.size.x - side - 1, node.pos.y + node.size.y - side - 1, side,
                  side);
}

void DrawNodeStateIcon(wxGraphicsContext *gc, const wxRect &node_rect, NodeStateIconKind kind) {
    const double cx = node_rect.x + node_rect.width - 10.0;
    const double cy = node_rect.y + node_rect.height - 10.0;
    const wxColour green(52, 168, 83);
    const wxColour gray(160, 160, 168);
    const wxColour red(255, 59, 48);

    if (kind == NodeStateIconKind::Enabled || kind == NodeStateIconKind::Disabled) {
        const double r = 4.0;
        gc->SetBrush(wxBrush(kind == NodeStateIconKind::Enabled ? green : gray));
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->DrawEllipse(cx - r, cy - r, r * 2.0, r * 2.0);
        return;
    }

    if (kind == NodeStateIconKind::Succeeded) {
        wxGraphicsPath check = gc->CreatePath();
        check.MoveToPoint(cx - 4.0, cy + 0.5);
        check.AddLineToPoint(cx - 1.0, cy + 3.5);
        check.AddLineToPoint(cx + 4.5, cy - 3.5);
        gc->SetPen(wxPen(green, 2));
        gc->SetBrush(*wxTRANSPARENT_BRUSH);
        gc->StrokePath(check);
        return;
    }

    /* Failed — red cross. */
    gc->SetPen(wxPen(red, 2));
    gc->StrokeLine(cx - 3.5, cy - 3.5, cx + 3.5, cy + 3.5);
    gc->StrokeLine(cx + 3.5, cy - 3.5, cx - 3.5, cy + 3.5);
}

void DrawNodeKindBadge(wxGraphicsContext *gc, const wxRect &node_rect, bool has_input_variables) {
    /* Sit on the top-right corner; keep clear of the role icon (left) and title. */
    const double cx = node_rect.x + node_rect.width - 9.0;
    const double cy = node_rect.y + 8.0;
    const wxColour ink(110, 110, 120);

    if (has_input_variables) {
        wxFont badge_font(7, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
        gc->SetFont(badge_font, ink);
        double tw = 0;
        double th = 0;
        gc->GetTextExtent("V", &tw, &th);
        gc->DrawText("V", cx - tw * 0.5, cy - th * 0.55);
        return;
    }

    /* Hollow △ (plain fixed node). */
    wxGraphicsPath tri = gc->CreatePath();
    tri.MoveToPoint(cx, cy - 4.5);
    tri.AddLineToPoint(cx + 4.5, cy + 3.5);
    tri.AddLineToPoint(cx - 4.5, cy + 3.5);
    tri.CloseSubpath();
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->SetPen(wxPen(ink, 1));
    gc->StrokePath(tri);
}

wxPoint NodeLeftPort(const wxPoint &pos, const wxSize &size) {
    return wxPoint(pos.x, pos.y + size.y / 2);
}

wxPoint NodeRightPort(const wxPoint &pos, const wxSize &size) {
    return wxPoint(pos.x + size.x, pos.y + size.y / 2);
}

wxPoint NodeTopPort(const wxPoint &pos, const wxSize &size) {
    return wxPoint(pos.x + size.x / 2, pos.y);
}

wxPoint NodeBottomPort(const wxPoint &pos, const wxSize &size) {
    return wxPoint(pos.x + size.x / 2, pos.y + size.y);
}

wxPoint NodePortPoint(const wxPoint &pos, const wxSize &size, NodePortSide side) {
    switch (side) {
    case NodePortSide::Left:
        return NodeLeftPort(pos, size);
    case NodePortSide::Right:
        return NodeRightPort(pos, size);
    case NodePortSide::Top:
        return NodeTopPort(pos, size);
    case NodePortSide::Bottom:
        return NodeBottomPort(pos, size);
    }
    return NodeLeftPort(pos, size);
}

void DedupePoints(std::vector<wxPoint> &pts) {
    std::vector<wxPoint> out;
    for (const wxPoint &p : pts) {
        if (out.empty() || out.back().x != p.x || out.back().y != p.y) {
            out.push_back(p);
        }
    }
    pts.swap(out);
}

// Connect right-mid of source to left-mid of destination (same row).
std::vector<wxPoint> RouteBetweenPorts(const wxPoint &from_right, const wxPoint &to_left) {
    std::vector<wxPoint> pts;
    pts.push_back(from_right);

    if (from_right.y == to_left.y) {
        pts.push_back(to_left);
        DedupePoints(pts);
        return pts;
    }

    const int x_stub = from_right.x + kRouteStub;
    pts.emplace_back(x_stub, from_right.y);
    pts.emplace_back(x_stub, to_left.y);
    pts.push_back(to_left);
    DedupePoints(pts);
    return pts;
}

/* Wrap to next row: right → down → left past node → down → right into left-center.
 *
 *                             --.
 *       .-------------------'
 *       `---->[ node ]
 */
std::vector<wxPoint> RouteWrapToNextRow(const wxPoint &from_right, const wxPoint &to_left, int row_right_x,
                                        int next_row_left_x, int gutter_y) {
    /* Folds stay beside endpoints — see graph_router::route_wrap_to_next_row. */
    (void)row_right_x;
    (void)next_row_left_x;
    int x_out = from_right.x + kRouteStub;
    int x_in = to_left.x - kRouteStub;
    if (x_in >= x_out) {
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

    std::vector<wxPoint> pts;
    pts.push_back(from_right);
    pts.emplace_back(x_out, from_right.y); /* right */
    pts.emplace_back(x_out, gutter_y);     /* down */
    pts.emplace_back(x_in, gutter_y);      /* left to fold above target */
    pts.emplace_back(x_in, to_left.y);     /* down/up to left-center height */
    pts.push_back(to_left);                /* short leading edge → into left-center */
    DedupePoints(pts);
    return pts;
}

static wxPoint PortOutStub(const wxPoint &port, NodePortSide side) {
    switch (side) {
    case NodePortSide::Left:
        return wxPoint(port.x - kRouteStub, port.y);
    case NodePortSide::Right:
        return wxPoint(port.x + kRouteStub, port.y);
    case NodePortSide::Top:
        return wxPoint(port.x, port.y - kRouteStub);
    case NodePortSide::Bottom:
        return wxPoint(port.x, port.y + kRouteStub);
    }
    return port;
}

std::vector<wxPoint> RoutePortToPort(const wxPoint &from, NodePortSide from_side, const wxPoint &to,
                                    NodePortSide to_side) {
    std::vector<wxPoint> pts;
    const wxPoint a = PortOutStub(from, from_side);
    const wxPoint b = PortOutStub(to, to_side);
    pts.push_back(from);
    pts.push_back(a);

    if (a.x == b.x || a.y == b.y) {
        pts.push_back(b);
    } else if ((from_side == NodePortSide::Left || from_side == NodePortSide::Right) &&
               (to_side == NodePortSide::Left || to_side == NodePortSide::Right)) {
        pts.emplace_back(a.x, b.y);
        pts.push_back(b);
    } else if ((from_side == NodePortSide::Top || from_side == NodePortSide::Bottom) &&
               (to_side == NodePortSide::Top || to_side == NodePortSide::Bottom)) {
        pts.emplace_back(b.x, a.y);
        pts.push_back(b);
    } else if (from_side == NodePortSide::Left || from_side == NodePortSide::Right) {
        pts.emplace_back(a.x, b.y);
        pts.push_back(b);
    } else {
        pts.emplace_back(b.x, a.y);
        pts.push_back(b);
    }

    pts.push_back(to);
    DedupePoints(pts);
    return pts;
}

bool IsZWrapToNextRow(const wxPoint &from_pos, const wxSize &from_size, const wxPoint &to_pos,
                      const wxSize &to_size) {
    const int from_bottom = from_pos.y + from_size.y;
    if (to_pos.y < from_bottom + kBranchGap * 2) {
        return false;
    }
    /* Only when target is to the left (row wrap); else vertical/orthogonal. */
    const int from_cx = from_pos.x + from_size.x / 2;
    const int to_cx = to_pos.x + to_size.x / 2;
    return to_cx < from_cx;
}

bool ParseZWrapEdge(const std::vector<wxPoint> &pts, wxPoint *from_right, wxPoint *to_left, int *x_out,
                    int *gutter_y, int *x_in) {
    /* Expected: from → (x_out,from.y) → (x_out,gutter) → (x_in,gutter) → (x_in,to.y) → to */
    if (pts.size() < 6 || !from_right || !to_left || !x_out || !gutter_y || !x_in) {
        return false;
    }
    const wxPoint &a = pts.front();
    const wxPoint &b = pts.back();
    if (b.y <= a.y || b.x >= a.x) {
        return false;
    }
    /* Find the long horizontal segment (shared bus candidate). */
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

std::vector<wxPoint> BuildZWrapEdge(const wxPoint &from_right, const wxPoint &to_left, int x_out, int gutter_y,
                                   int x_in) {
    std::vector<wxPoint> pts;
    pts.push_back(from_right);
    pts.emplace_back(x_out, from_right.y);
    pts.emplace_back(x_out, gutter_y);
    pts.emplace_back(x_in, gutter_y);
    pts.emplace_back(x_in, to_left.y);
    pts.push_back(to_left);
    DedupePoints(pts);
    return pts;
}

static void ChooseNodePorts(const wxPoint &from_pos, const wxSize &from_size, const wxPoint &to_pos,
                            const wxSize &to_size, NodePortSide &from_side, NodePortSide &to_side) {
    const int from_cx = from_pos.x + from_size.x / 2;
    const int from_cy = from_pos.y + from_size.y / 2;
    const int to_cx = to_pos.x + to_size.x / 2;
    const int to_cy = to_pos.y + to_size.y / 2;
    const int dx = to_cx - from_cx;
    const int dy = to_cy - from_cy;

    if (std::abs(dx) >= std::abs(dy)) {
        if (dx >= 0) {
            from_side = NodePortSide::Right;
            to_side = NodePortSide::Left;
        } else {
            from_side = NodePortSide::Left;
            to_side = NodePortSide::Right;
        }
    } else if (dy >= 0) {
        from_side = NodePortSide::Bottom;
        to_side = NodePortSide::Top;
    } else {
        from_side = NodePortSide::Top;
        to_side = NodePortSide::Bottom;
    }
}

std::vector<wxPoint> RouteNodeToNode(const wxPoint &from_pos, const wxSize &from_size, const wxPoint &to_pos,
                                    const wxSize &to_size) {
    if (IsZWrapToNextRow(from_pos, from_size, to_pos, to_size)) {
        const wxPoint from = NodeRightPort(from_pos, from_size);
        const wxPoint to = NodeLeftPort(to_pos, to_size);
        const int gutter_y = (from_pos.y + from_size.y + to_pos.y) / 2;
        return RouteWrapToNextRow(from, to, from_pos.x + from_size.x, to_pos.x, gutter_y);
    }

    NodePortSide from_side = NodePortSide::Right;
    NodePortSide to_side = NodePortSide::Left;
    ChooseNodePorts(from_pos, from_size, to_pos, to_size, from_side, to_side);
    return RoutePortToPort(NodePortPoint(from_pos, from_size, from_side), from_side,
                           NodePortPoint(to_pos, to_size, to_side), to_side);
}

std::vector<wxPoint> RoutePointToNode(const wxPoint &from, const wxPoint &to_pos, const wxSize &to_size) {
    const int to_cx = to_pos.x + to_size.x / 2;
    const int to_cy = to_pos.y + to_size.y / 2;
    const int dx = to_cx - from.x;
    const int dy = to_cy - from.y;
    NodePortSide to_side;
    if (std::abs(dx) >= std::abs(dy)) {
        to_side = dx >= 0 ? NodePortSide::Left : NodePortSide::Right;
    } else {
        to_side = dy >= 0 ? NodePortSide::Top : NodePortSide::Bottom;
    }
    /* Hub/point → next-row node: Z-wrap only when heading left. */
    if (to_pos.y >= from.y + kBranchGap * 2 && to_cx < from.x) {
        const wxPoint to = NodeLeftPort(to_pos, to_size);
        const int gutter_y = (from.y + to_pos.y) / 2;
        return RouteWrapToNextRow(from, to, from.x, to_pos.x, gutter_y);
    }
    const NodePortSide from_side =
        (std::abs(dx) >= std::abs(dy)) ? (dx >= 0 ? NodePortSide::Right : NodePortSide::Left)
                                      : (dy >= 0 ? NodePortSide::Bottom : NodePortSide::Top);
    return RoutePortToPort(from, from_side, NodePortPoint(to_pos, to_size, to_side), to_side);
}

std::vector<wxPoint> RouteNodeToPoint(const wxPoint &from_pos, const wxSize &from_size, const wxPoint &to) {
    const int from_cx = from_pos.x + from_size.x / 2;
    const int from_cy = from_pos.y + from_size.y / 2;
    const int dx = to.x - from_cx;
    const int dy = to.y - from_cy;
    if (to.y >= from_pos.y + from_size.y + kBranchGap * 2 && to.x < from_cx) {
        const wxPoint from = NodeRightPort(from_pos, from_size);
        const int gutter_y = (from_pos.y + from_size.y + to.y) / 2;
        return RouteWrapToNextRow(from, to, from_pos.x + from_size.x, to.x, gutter_y);
    }
    NodePortSide from_side;
    if (std::abs(dx) >= std::abs(dy)) {
        from_side = dx >= 0 ? NodePortSide::Right : NodePortSide::Left;
    } else {
        from_side = dy >= 0 ? NodePortSide::Bottom : NodePortSide::Top;
    }
    const NodePortSide to_side =
        (std::abs(dx) >= std::abs(dy)) ? (dx >= 0 ? NodePortSide::Left : NodePortSide::Right)
                                      : (dy >= 0 ? NodePortSide::Top : NodePortSide::Bottom);
    return RoutePortToPort(NodePortPoint(from_pos, from_size, from_side), from_side, to, to_side);
}

void DrawArrowHead(wxGraphicsContext *gc, double tip_x, double tip_y, double dir_x, double dir_y,
                   double size, const wxColour &col) {
    const double len = std::hypot(dir_x, dir_y);
    if (len < 0.001) {
        return;
    }
    const double ux = dir_x / len;
    const double uy = dir_y / len;
    const double back_x = tip_x - ux * size;
    const double back_y = tip_y - uy * size;
    const double wing = size * 0.45;
    wxGraphicsPath path = gc->CreatePath();
    path.MoveToPoint(tip_x, tip_y);
    path.AddLineToPoint(back_x - uy * wing, back_y + ux * wing);
    path.AddLineToPoint(back_x + uy * wing, back_y - ux * wing);
    path.CloseSubpath();
    gc->SetBrush(wxBrush(col));
    gc->SetPen(*wxTRANSPARENT_PEN);
    gc->FillPath(path);
}

void StrokeRoundedPath(wxGraphicsContext *gc, const std::vector<wxPoint> &pts, double corner_r) {
    if (pts.size() < 2) {
        return;
    }

    /* Always stroke orthogonal legs with StrokeLine. Rounded corners are short
     * independent paths. (One big path, or StrokePath between long StrokeLines,
     * was dropping the Z-wrap left fold after the bus under wx/Cairo.) */
    if (pts.size() == 2 || corner_r < 0.5) {
        for (size_t i = 0; i + 1 < pts.size(); i++) {
            gc->StrokeLine(pts[i].x, pts[i].y, pts[i + 1].x, pts[i + 1].y);
        }
        return;
    }

    double cur_x = pts[0].x;
    double cur_y = pts[0].y;

    for (size_t i = 1; i + 1 < pts.size(); i++) {
        const wxPoint &prev = pts[i - 1];
        const wxPoint &corner = pts[i];
        const wxPoint &next = pts[i + 1];

        const double in_x = static_cast<double>(corner.x) - prev.x;
        const double in_y = static_cast<double>(corner.y) - prev.y;
        const double out_x = static_cast<double>(next.x) - corner.x;
        const double out_y = static_cast<double>(next.y) - corner.y;
        const double in_len = std::hypot(in_x, in_y);
        const double out_len = std::hypot(out_x, out_y);
        if (in_len < 0.001 || out_len < 0.001) {
            gc->StrokeLine(cur_x, cur_y, corner.x, corner.y);
            cur_x = corner.x;
            cur_y = corner.y;
            continue;
        }

        const double r = std::min(corner_r, std::min(in_len, out_len) * 0.45);
        const double in_ux = in_x / in_len;
        const double in_uy = in_y / in_len;
        const double out_ux = out_x / out_len;
        const double out_uy = out_y / out_len;

        const double start_x = corner.x - in_ux * r;
        const double start_y = corner.y - in_uy * r;
        const double end_x = corner.x + out_ux * r;
        const double end_y = corner.y + out_uy * r;

        if (std::hypot(start_x - cur_x, start_y - cur_y) >= 0.001) {
            gc->StrokeLine(cur_x, cur_y, start_x, start_y);
        }

        /* Tiny axis-aligned L instead of a quad curve — avoids Cairo path bugs
         * while keeping a visible bend. */
        gc->StrokeLine(start_x, start_y, corner.x, corner.y);
        gc->StrokeLine(corner.x, corner.y, end_x, end_y);
        cur_x = end_x;
        cur_y = end_y;
    }

    gc->StrokeLine(cur_x, cur_y, pts.back().x, pts.back().y);
}

void AppendEdge(std::vector<SopGraphEdge> &edges, const std::vector<wxPoint> &pts, bool on_active,
                bool is_fork, bool show_arrow) {
    if (pts.size() < 2) {
        return;
    }
    SopGraphEdge edge;
    edge.points.reserve(pts.size());
    for (const wxPoint &p : pts) {
        edge.points.emplace_back(p.x, p.y);
    }
    edge.on_active_path = on_active;
    edge.is_fork = is_fork;
    edge.show_arrow = show_arrow;
    edges.push_back(edge);
}

/* Hub (column box port) ↔ node side port: always an orthogonal L via hub.x.
 * (Using to.y when drawing port→hub collapsed to a diagonal and crossed.) */
std::vector<wxPoint> RouteHubToPort(const wxPoint &hub, const wxPoint &port, bool hub_is_start) {
    std::vector<wxPoint> pts;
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
    DedupePoints(pts);
    return pts;
}



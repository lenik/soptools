#ifndef GUI_GRAPH_CANVAS_LAYOUT_HPP
#define GUI_GRAPH_CANVAS_LAYOUT_HPP

#include "model/model.hpp"
#include "gui/graph_canvas.hpp"

#include <wx/bitmap.h>
#include <wx/dc.h>
#include <wx/font.h>
#include <wx/graphics.h>
#include <wx/string.h>
#include <vector>


#include "engine/engine.hpp"

#include <wx/dc.h>

constexpr int kColGap = 28;
constexpr int kBranchGap = 20;
constexpr int kBranchColGap = kColGap * 2;
constexpr int kHubColW = 12;
constexpr int kHubGap = 24; /* parent-stack ↔ hub ↔ following column */
constexpr int kMarginX = 48;
constexpr int kMarginY = 36;
/* Horizontal fit check for column wrapping — keep small so we do not wrap early
 * and leave a large empty gap on the right of the viewport. */
constexpr int kLayoutFitMargin = 8;
constexpr int kRowGap = 44;
constexpr int kHitPad = 4;
constexpr int kMinNodeW = 88;
constexpr int kMaxNodeW = 132;
constexpr int kMinNodeH = 40;
constexpr int kTextLeft = 30;
constexpr int kPadX = 8;
constexpr int kPadY = 8;
constexpr int kStatusW = 16; /* reserved right margin for state icon */
constexpr int kStateIconHit = 18; /* clickable state-icon box */
constexpr int kRouteStub = 10;
constexpr int kRouteCornerGraph = 8;
constexpr int kColBoxPad = 12;
constexpr int kWrapGutter = 28;
/* First column X — leave kWrapGutter so Z-wrap's left fold (node.x - gutter)
 * stays inside the content bbox that CenterPan keeps on-screen with the nodes.
 * Right side: row budget also reserves kWrapGutter for the exit fold. */
constexpr int kFlowLeft = kMarginX + kWrapGutter;

enum class NodePortSide { Left, Right, Top, Bottom };

/* Per-node run/enablement glyph (bottom-right). */
enum class NodeStateIconKind {
    Enabled,   /* green dot */
    Disabled,  /* gray dot */
    Succeeded, /* green check */
    Failed,    /* red cross */
};

struct NodeMeasure {
    wxSize size;
    wxString title_text;
    int line_count = 1;
    bool show_check = false;
    bool show_error = false;
    bool has_input_variables = false;
};

constexpr int kEdgePenActive = 2;
constexpr int kEdgePenFork = 1;
constexpr double kArrowHeadActive = 10.0;

NodeMeasure MeasureNode(const SopStep &step, const std::string &step_id, SopEngine *engine, wxDC &dc);

wxBitmap RoleBitmap(const SopStep &step, const wxSize &size);
wxString SimplifiedTitle(const SopStep &step);
wxFont NodeFont(const wxFont &base);
wxString WrapTitle(wxDC &dc, const wxString &text, int max_text_w, int max_lines, int &line_count);
NodeStateIconKind NodeStateIconFor(const SopGraphNode &node);
/* Graph-space hit box for the bottom-right state icon. */
wxRect NodeStateIconGraphRect(const SopGraphNode &node);
void DrawNodeStateIcon(wxGraphicsContext *gc, const wxRect &node_rect, NodeStateIconKind kind);
/* Top-right kind badge: V = variant (inputs); hollow △ = plain fixed. */
void DrawNodeKindBadge(wxGraphicsContext *gc, const wxRect &node_rect, bool has_input_variables);
wxPoint NodeLeftPort(const wxPoint &pos, const wxSize &size);
wxPoint NodeRightPort(const wxPoint &pos, const wxSize &size);
wxPoint NodeTopPort(const wxPoint &pos, const wxSize &size);
wxPoint NodeBottomPort(const wxPoint &pos, const wxSize &size);
wxPoint NodePortPoint(const wxPoint &pos, const wxSize &size, NodePortSide side);
void DedupePoints(std::vector<wxPoint> &pts);
std::vector<wxPoint> RouteBetweenPorts(const wxPoint &from_right, const wxPoint &to_left);
std::vector<wxPoint> RouteWrapToNextRow(const wxPoint &from_right, const wxPoint &to_left, int row_right_x,
                                        int next_row_left_x, int gutter_y);
/* True when target sits on a lower row and to the left (Z-wrap); not for vertical. */
bool IsZWrapToNextRow(const wxPoint &from_pos, const wxSize &from_size, const wxPoint &to_pos,
                      const wxSize &to_size);
/* Orthogonal route between arbitrary node ports (stubs + one bend). */
std::vector<wxPoint> RoutePortToPort(const wxPoint &from, NodePortSide from_side, const wxPoint &to,
                                    NodePortSide to_side);
/* Pick L/R/T/B ports and route; Z-wrap into the target's left-center with a leading stub. */
std::vector<wxPoint> RouteNodeToNode(const wxPoint &from_pos, const wxSize &from_size, const wxPoint &to_pos,
                                    const wxSize &to_size);
std::vector<wxPoint> RoutePointToNode(const wxPoint &from, const wxPoint &to_pos, const wxSize &to_size);
std::vector<wxPoint> RouteNodeToPoint(const wxPoint &from_pos, const wxSize &from_size, const wxPoint &to);
/* Detect / rebuild Z-wrap polyline (right → down → left bus → into target). */
bool ParseZWrapEdge(const std::vector<wxPoint> &pts, wxPoint *from_right, wxPoint *to_left, int *x_out,
                    int *gutter_y, int *x_in);
std::vector<wxPoint> BuildZWrapEdge(const wxPoint &from_right, const wxPoint &to_left, int x_out, int gutter_y,
                                   int x_in);
void DrawArrowHead(wxGraphicsContext *gc, double tip_x, double tip_y, double dir_x, double dir_y, double size, const wxColour &col);
void StrokeRoundedPath(wxGraphicsContext *gc, const std::vector<wxPoint> &pts, double corner_r);
void AppendEdge(std::vector<SopGraphEdge> &edges, const std::vector<wxPoint> &pts, bool on_active, bool is_fork, bool show_arrow = false);
std::vector<wxPoint> RouteHubToPort(const wxPoint &hub, const wxPoint &port, bool hub_is_start);

#endif /* GUI_GRAPH_CANVAS_LAYOUT_HPP */

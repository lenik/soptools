/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "graph/graph_model.hpp"
#include "graph/graph_router.hpp"

#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>

using namespace sopgraph;

static int g_fails = 0;

#define CHECK(cond)                                                                                      \
    do {                                                                                                 \
        if (!(cond)) {                                                                                   \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << " " << #cond << "\n";               \
            g_fails++;                                                                                   \
        }                                                                                                \
    } while (0)

static SopDefinition make_hub_def() {
    SopDefinition def;
    SopStep a;
    a.seq = 4;
    a.variant = 'a';
    a.role = SopRole::Code;
    a.name = "parent_a";
    a.parents = {};
    def.steps["004acode"] = a;

    SopStep b;
    b.seq = 7;
    b.variant = 'z';
    b.role = SopRole::Code;
    b.name = "parent_b";
    b.parents = {"004a"};
    def.steps["007zcode"] = b;

    SopStep c;
    c.seq = 10;
    c.variant = 'a';
    c.role = SopRole::Code;
    c.name = "child";
    c.parents = {"hub1"};
    def.steps["010acode"] = c;

    SopJoinHub hub;
    hub.id = "hub1";
    hub.parents = {"004a", "007z"};
    def.join_hubs.push_back(hub);

    def.seq_order = {4, 7, 10};
    def.branch_groups[4] = {4, SopBranchKind::None, {"004acode"}};
    def.branch_groups[7] = {7, SopBranchKind::None, {"007zcode"}};
    def.branch_groups[10] = {10, SopBranchKind::None, {"010acode"}};
    return def;
}

static SopDefinition make_select_def() {
    SopDefinition def;
    SopStep p;
    p.seq = 90;
    p.variant = 'a';
    p.role = SopRole::Code;
    p.name = "write_api";
    def.steps["090acode"] = p;

    SopStep a;
    a.seq = 100;
    a.variant = 'a';
    a.role = SopRole::Chat;
    a.name = "create_workflows";
    a.parents = {"090a"};
    def.steps["100achat"] = a;

    SopStep z;
    z.seq = 100;
    z.variant = 'z';
    z.role = SopRole::Code;
    z.name = "create_workflows";
    z.parents = {"090a"};
    def.steps["100zcode"] = z;

    SopStep n;
    n.seq = 110;
    n.variant = 'a';
    n.role = SopRole::Code;
    n.name = "next";
    n.parents = {"100a"}; /* will resolve; for join test we add hub */
    def.steps["110acode"] = n;

    /* Multi-parent next from both alts → hub */
    n.parents = {"hub1"};
    def.steps["110acode"] = n;
    SopJoinHub hub;
    hub.id = "hub1";
    hub.parents = {"100a", "100z"};
    def.join_hubs.push_back(hub);

    /* Rewrite 100 children to hub — already parent hub1 on 110 */
    def.seq_order = {90, 100, 110};
    def.branch_groups[90] = {90, SopBranchKind::None, {"090acode"}};
    def.branch_groups[100] = {100, SopBranchKind::Select, {"100achat", "100zcode"}};
    def.branch_groups[110] = {110, SopBranchKind::None, {"110acode"}};
    return def;
}

static void place_step(GraphModel &m, const std::string &id, int seq, int x, int y, bool active = true) {
    auto s = std::make_unique<StepNode>();
    s->id = id;
    s->step_id = id;
    s->seq = seq;
    s->pos = {x, y};
    s->size = {100, 40};
    s->on_active_path = active;
    s->title_text = id;
    m.add_step(std::move(s));
}

static void test_zwrap_enters_left() {
    GraphPoint from{400, 40};
    GraphSize fs{100, 40};
    GraphPoint to{48, 200};
    GraphSize ts{100, 40};
    CHECK(is_zwrap_to_next_row(from, fs, to, ts));
    auto pts = route_node_to_node(from, fs, to, ts);
    CHECK(pts.size() >= 4);
    CHECK(pts.front().x == from.x + fs.x); /* exit parent right */
    CHECK(pts.back().x == to.x);           /* left port x */
    CHECK(pts.back().y == to.y + ts.y / 2);
    /* Left fold (bus → down into target) stays on-canvas, not past x=0. */
    CHECK(pts.size() >= 6);
    CHECK(pts[3].x >= 0);
    CHECK(pts[3].x < to.x);
    CHECK(pts[4].x == pts[3].x);
}

static void test_zwrap_fold_beside_endpoints() {
    /* Folds are short stubs beside src/dst — not far past the row edges. */
    GraphPoint from{300, 20};
    GraphSize fs{80, 40};
    GraphPoint to{40, 160};
    GraphSize ts{80, 40};
    const GraphPoint from_r = port_right(from, fs);
    const GraphPoint to_l = port_left(to, ts);
    auto pts = route_wrap_to_next_row(from_r, to_l, from.x + fs.x, to.x, (from.y + fs.y + to.y) / 2);
    CHECK(pts.size() == 6);
    CHECK(pts[1].x == from_r.x + kRouteStub);
    CHECK(pts[3].x == to_l.x - kRouteStub);
    CHECK(pts[3].x < to_l.x);
    CHECK(pts[5] == to_l);
}

static void test_node_to_point_zwrap_five_fold() {
    /* Parent → left fork on next row must be 5-fold from parent right. */
    GraphPoint from{400, 40};
    GraphSize fs{100, 40};
    GraphPoint fork{48, 220};
    auto pts = route_node_to_point(from, fs, fork);
    CHECK(pts.size() == 6); /* 5 segments */
    CHECK(pts.front().x == from.x + fs.x);
    CHECK(pts.front().y == from.y + fs.y / 2);
    CHECK(pts.back() == fork);
    CHECK(pts[1].x > pts.front().x); /* right stub */
    CHECK(pts[3].x < pts[2].x);     /* bus runs left */
    CHECK(pts[4].x == pts[3].x);     /* vertical at fork x */
}

static void test_vertical_not_zwrap() {
    /* Child directly below — use Bottom→Top, not Z-wrap. */
    GraphPoint from{100, 40};
    GraphSize fs{100, 40};
    GraphPoint to{100, 200};
    GraphSize ts{100, 40};
    CHECK(!is_zwrap_to_next_row(from, fs, to, ts));
    auto pts = route_node_to_node(from, fs, to, ts);
    CHECK(pts.front().y == from.y + fs.y); /* bottom port */
    CHECK(pts.back().y == to.y);           /* top port */
}

static void test_bus_coalesce() {
    std::vector<GraphEdge> edges;
    GraphEdge e1;
    e1.from_id = "a";
    e1.to_id = "c";
    e1.points = build_zwrap_edge({200, 40}, {50, 200}, 220, 120, 40);
    GraphEdge e2;
    e2.from_id = "b";
    e2.to_id = "c";
    e2.points = build_zwrap_edge({200, 80}, {50, 200}, 230, 140, 30);
    edges.push_back(e1);
    edges.push_back(e2);
    coalesce_zwrap_buses(edges);
    GraphPoint f1, t1, f2, t2;
    int xo1, g1, xi1, xo2, g2, xi2;
    CHECK(parse_zwrap_edge(edges[0].points, &f1, &t1, &xo1, &g1, &xi1));
    CHECK(parse_zwrap_edge(edges[1].points, &f2, &t2, &xo2, &g2, &xi2));
    CHECK(g1 == g2);   /* shared bus y */
    CHECK(xi1 == xi2); /* same child → shared x_in */
}

static void test_bus_fork_enters_left() {
    /* Same parent → two children on next row: shared bus, shared left fork. */
    std::vector<GraphEdge> edges;
    GraphEdge e1;
    e1.from_id = "p";
    e1.to_id = "c1";
    e1.points = build_zwrap_edge({400, 40}, {80, 200}, 420, 120, 70);
    GraphEdge e2;
    e2.from_id = "p";
    e2.to_id = "c2";
    e2.points = build_zwrap_edge({400, 40}, {80, 260}, 430, 130, 60);
    edges.push_back(e1);
    edges.push_back(e2);
    coalesce_zwrap_buses(edges);
    GraphPoint f1, t1, f2, t2;
    int xo1, g1, xi1, xo2, g2, xi2;
    CHECK(parse_zwrap_edge(edges[0].points, &f1, &t1, &xo1, &g1, &xi1));
    CHECK(parse_zwrap_edge(edges[1].points, &f2, &t2, &xo2, &g2, &xi2));
    CHECK(f1.x == 400 && f2.x == 400); /* both exit parent right */
    CHECK(g1 == g2);
    CHECK(xo1 == xo2); /* shared exit column */
    CHECK(xi1 == xi2); /* shared left fork before children */
    CHECK(xi1 < t1.x && xi2 < t2.x);
}

static void test_multiparent_io() {
    SopDefinition def = make_hub_def();
    GraphModel m;
    place_step(m, "004acode", 4, 40, 40);
    place_step(m, "007zcode", 7, 40, 100);
    place_step(m, "010acode", 10, 200, 70);
    m.seed_hubs(def);
    JoinNode *hub = m.find_join("hub1");
    CHECK(hub);
    hub->pos = {160, 70};
    m.bind_hub_io(def, {"004acode", "010acode"});
    m.wire_edges(def);
    int to_hub = 0;
    int from_hub = 0;
    for (const GraphEdge &e : m.edges()) {
        if (e.to_id == "hub1") {
            to_hub++;
        }
        if (e.from_id == "hub1") {
            from_hub++;
        }
    }
    CHECK(to_hub == 2);
    CHECK(from_hub == 1);
}

static void test_lone_option_still_wires_to_hub() {
    /* Branch group has a/z, but only the active alt is on the canvas (excluded
     * alt omitted). Must still draw visible_alt → hub (not a gap before hub). */
    SopDefinition def;
    SopStep a;
    a.seq = 40;
    a.variant = 'a';
    a.role = SopRole::Chat;
    a.name = "create_seed";
    def.steps["040achat"] = a;
    SopStep z;
    z.seq = 40;
    z.variant = 'z';
    z.role = SopRole::Code;
    z.name = "create_seed";
    def.steps["040zcode"] = z;
    SopStep n;
    n.seq = 50;
    n.variant = 'a';
    n.role = SopRole::Chat;
    n.name = "write_backend";
    n.parents = {"hub1"};
    def.steps["050achat"] = n;
    SopJoinHub hub;
    hub.id = "hub1";
    hub.parents = {"040a", "040z"};
    def.join_hubs.push_back(hub);
    def.seq_order = {40, 50};
    def.branch_groups[40] = {40, SopBranchKind::Select, {"040achat", "040zcode"}};
    def.branch_groups[50] = {50, SopBranchKind::None, {"050achat"}};

    GraphModel m;
    place_step(m, "040achat", 40, 40, 80, true);
    /* 040zcode intentionally not placed — excluded from view */
    place_step(m, "050achat", 50, 200, 80, true);
    m.seed_hubs(def);
    JoinNode *j = m.find_join("hub1");
    CHECK(j);
    j->pos = {160, 90};
    m.bind_hub_io(def, {"040achat", "050achat"});
    m.wire_edges(def);

    int alt_to_hub = 0;
    int hub_to_next = 0;
    for (const GraphEdge &e : m.edges()) {
        if (e.from_id == "040achat" && e.to_id == "hub1") {
            alt_to_hub++;
        }
        if (e.from_id == "hub1" && e.to_id == "050achat") {
            hub_to_next++;
        }
    }
    CHECK(alt_to_hub == 1);
    CHECK(hub_to_next == 1);
}

static void test_select_single_merge_exit() {
    SopDefinition def = make_select_def();
    GraphModel m;
    place_step(m, "090acode", 90, 40, 80);
    place_step(m, "100achat", 100, 200, 40, true);
    place_step(m, "100zcode", 100, 200, 100, false);
    place_step(m, "110acode", 110, 360, 70);
    m.seed_hubs(def);
    JoinNode *hub = m.find_join("hub1");
    CHECK(hub);
    hub->pos = {320, 70};
    m.bind_hub_io(def, {"090acode", "100achat", "110acode"});
    /* 100 alts are hub parents; children of 090 */
    m.wire_edges(def);

    const std::string ml = "merge:100:L";
    const std::string mr = "merge:100:R";
    int merge_exit_to_hub = 0;
    int alt_to_hub = 0;
    int fan_out = 0;
    int enter = 0;
    int direct_090 = 0;
    int fan_in = 0;
    int from_090 = 0;
    for (const GraphEdge &e : m.edges()) {
        if (e.from_id == mr && e.to_id == "hub1") {
            merge_exit_to_hub++;
        }
        if (e.to_id == "hub1" && (e.from_id == "100achat" || e.from_id == "100zcode")) {
            alt_to_hub++;
        }
        if (e.to_id == mr && (e.from_id == "100achat" || e.from_id == "100zcode")) {
            fan_out++;
        }
        if (e.from_id == "090acode" && e.to_id == ml) {
            enter++;
        }
        if (e.from_id == "090acode" && (e.to_id == "100achat" || e.to_id == "100zcode")) {
            direct_090++;
        }
        if (e.from_id == ml && (e.to_id == "100achat" || e.to_id == "100zcode")) {
            fan_in++;
        }
        if (e.from_id == "090acode") {
            from_090++;
        }
    }
    CHECK(merge_exit_to_hub == 1);
    CHECK(alt_to_hub == 0); /* no per-option → join */
    CHECK(fan_out == 2);
    CHECK(enter == 1);      /* single 090 → merge-L */
    CHECK(direct_090 == 0); /* no duplicate 090 → option */
    CHECK(from_090 == 1);   /* only enter — no ghost 090→100 lines */
    CHECK(fan_in == 2);
}

static void test_share_reduced_keeps_io() {
    GraphModel m;
    auto j1 = std::make_unique<JoinNode>();
    j1->id = "j1";
    j1->join_kind = JoinKind::Placeholder;
    j1->parent_ids = {"p1", "p2"};
    j1->child_ids = {"c1"};
    j1->member_ids = {"h1"};
    j1->pos = {10, 10};
    auto j2 = std::make_unique<JoinNode>();
    j2->id = "j2";
    j2->join_kind = JoinKind::Placeholder;
    j2->parent_ids = {"p1", "p2"};
    j2->child_ids = {"c1"};
    j2->member_ids = {"h2"};
    j2->pos = {30, 10};
    m.add_join(std::move(j1));
    m.add_join(std::move(j2));
    m.reduce_joins();
    CHECK(m.joins().size() == 1);
    JoinNode *j = m.joins().front();
    CHECK(j->join_kind == JoinKind::ShareReduced);
    CHECK(j->parent_ids.size() == 2);
    CHECK(j->child_ids.size() == 1);
    CHECK(j->child_ids.front() == "c1");
}

static void test_conjoin_hub_placeholder() {
    GraphModel m;
    auto hub = std::make_unique<JoinNode>();
    hub->id = "hub1";
    hub->join_kind = JoinKind::MultiParent;
    hub->parent_ids = {"p1", "p2"};
    hub->child_ids = {"hidden1"};
    hub->pos = {100, 50};
    auto ph = std::make_unique<JoinNode>();
    ph->id = "ph1";
    ph->join_kind = JoinKind::Placeholder;
    ph->member_ids = {"hidden1"};
    ph->parent_ids = {"hub1"};
    ph->child_ids = {"c1"};
    ph->pos = {140, 50};
    m.add_join(std::move(hub));
    m.add_join(std::move(ph));
    m.reduce_joins();
    CHECK(m.joins().size() == 1);
    JoinNode *j = m.joins().front();
    CHECK(j->join_kind == JoinKind::ConJoin);
    CHECK(std::find(j->parent_ids.begin(), j->parent_ids.end(), "p1") != j->parent_ids.end());
    CHECK(std::find(j->child_ids.begin(), j->child_ids.end(), "c1") != j->child_ids.end());
    CHECK(std::find(j->child_ids.begin(), j->child_ids.end(), "hidden1") == j->child_ids.end());
}

static void test_hide_unrelated_preserves_hub_edges() {
    SopDefinition def = make_hub_def();
    /* Add unrelated leaf */
    SopStep leaf;
    leaf.seq = 99;
    leaf.variant = 'a';
    leaf.role = SopRole::Code;
    leaf.name = "leaf";
    leaf.parents = {"010a"};
    def.steps["099acode"] = leaf;
    def.seq_order.push_back(99);
    def.branch_groups[99] = {99, SopBranchKind::None, {"099acode"}};

    GraphModel m;
    place_step(m, "004acode", 4, 40, 40);
    place_step(m, "007zcode", 7, 40, 100);
    place_step(m, "010acode", 10, 200, 70);
    place_step(m, "099acode", 99, 360, 70);
    m.seed_hubs(def);
    m.find_join("hub1")->pos = {160, 70};
    m.bind_hub_io(def, {"004acode", "010acode", "099acode"});
    m.wire_edges(def);
    const size_t hub_edges_before = [&]() {
        size_t n = 0;
        for (const GraphEdge &e : m.edges()) {
            if (e.from_id == "hub1" || e.to_id == "hub1") {
                n++;
            }
        }
        return n;
    }();

    m.apply_hidden(def, {"099acode"});
    m.reduce_joins();
    m.wire_edges(def);
    size_t hub_edges_after = 0;
    for (const GraphEdge &e : m.edges()) {
        if (e.from_id == "hub1" || e.to_id == "hub1" || m.resolve_alias(e.from_id) == m.resolve_alias("hub1") ||
            m.resolve_alias(e.to_id) == m.resolve_alias("hub1")) {
            /* count edges touching hub or its alias */
            const std::string hub = m.resolve_alias("hub1");
            if (e.from_id == hub || e.to_id == hub) {
                hub_edges_after++;
            }
        }
    }
    CHECK(hub_edges_after == hub_edges_before);
}

static void test_hide_option_does_not_conjoin_hub() {
    /* Option is a *parent* of the hub — hide must leave hub intact (no con-join). */
    GraphModel m;
    auto hub = std::make_unique<JoinNode>();
    hub->id = "hub1";
    hub->join_kind = JoinKind::MultiParent;
    hub->parent_ids = {"100achat", "100zcode"};
    hub->child_ids = {"110acode"};
    hub->pos = {300, 50};
    m.add_join(std::move(hub));

    SopDefinition def;
    SopStep oa;
    oa.seq = 100;
    oa.variant = 'a';
    oa.role = SopRole::Chat;
    oa.name = "opt_a";
    oa.parents = {"090a"};
    def.steps["100achat"] = oa;
    SopStep oz = oa;
    oz.variant = 'z';
    oz.role = SopRole::Code;
    oz.name = "opt_z";
    def.steps["100zcode"] = oz;
    def.branch_groups[100] = {100, SopBranchKind::Select, {"100achat", "100zcode"}};
    place_step(m, "100achat", 100, 200, 40);
    place_step(m, "100zcode", 100, 200, 100, false);

    m.apply_hidden(def, {"100achat"});
    JoinNode *hub_mid = m.find_join("hub1");
    CHECK(hub_mid);
    CHECK(std::find(hub_mid->parent_ids.begin(), hub_mid->parent_ids.end(), "ph1") !=
          hub_mid->parent_ids.end());
    JoinNode *ph_mid = nullptr;
    for (JoinNode *j : m.joins()) {
        if (j->join_kind == JoinKind::Placeholder) {
            ph_mid = j;
            break;
        }
    }
    CHECK(ph_mid);
    CHECK(std::find(ph_mid->child_ids.begin(), ph_mid->child_ids.end(), "hub1") ==
          ph_mid->child_ids.end()); /* option≠hub child-chain */

    m.reduce_joins();
    bool saw_hub = false;
    bool saw_ph = false;
    bool saw_con = false;
    for (JoinNode *j : m.joins()) {
        if (j->join_kind == JoinKind::MultiParent && j->id == "hub1") {
            saw_hub = true;
        }
        if (j->join_kind == JoinKind::Placeholder) {
            saw_ph = true;
        }
        if (j->join_kind == JoinKind::ConJoin) {
            saw_con = true;
        }
    }
    CHECK(saw_hub);
    CHECK(saw_ph);
    CHECK(!saw_con);
}

static void test_hide_all_options_one_placeholder() {
    /* Hiding every option in a same-seq group → one placeholder (not twins). */
    GraphModel m;
    auto hub = std::make_unique<JoinNode>();
    hub->id = "hub1";
    hub->join_kind = JoinKind::MultiParent;
    hub->parent_ids = {"100achat", "100zcode"};
    hub->child_ids = {"110acode"};
    hub->pos = {300, 50};
    m.add_join(std::move(hub));

    SopDefinition def;
    SopStep oa;
    oa.seq = 100;
    oa.variant = 'a';
    oa.role = SopRole::Chat;
    oa.name = "opt_a";
    oa.parents = {"090a"};
    def.steps["100achat"] = oa;
    SopStep oz = oa;
    oz.variant = 'z';
    oz.role = SopRole::Code;
    oz.name = "opt_z";
    def.steps["100zcode"] = oz;
    def.branch_groups[100] = {100, SopBranchKind::Select, {"100achat", "100zcode"}};
    place_step(m, "100achat", 100, 200, 40);
    place_step(m, "100zcode", 100, 200, 100, false);

    m.apply_hidden(def, {"100achat", "100zcode"});
    m.reduce_joins();
    int ph_n = 0;
    int share_n = 0;
    bool saw_hub = false;
    bool saw_con = false;
    for (JoinNode *j : m.joins()) {
        if (j->join_kind == JoinKind::MultiParent && j->id == "hub1") {
            saw_hub = true;
        }
        if (j->join_kind == JoinKind::Placeholder) {
            ph_n++;
            CHECK(j->member_ids.size() == 2);
        }
        if (j->join_kind == JoinKind::ShareReduced) {
            share_n++;
        }
        if (j->join_kind == JoinKind::ConJoin) {
            saw_con = true;
        }
    }
    CHECK(saw_hub);
    CHECK(!saw_con);
    CHECK(ph_n + share_n == 1); /* one reduced stand-in for the options group */
}

static void test_alias_resolve() {
    GraphModel m;
    auto j1 = std::make_unique<JoinNode>();
    j1->id = "a";
    j1->parent_ids = {"p"};
    j1->child_ids = {"c"};
    auto j2 = std::make_unique<JoinNode>();
    j2->id = "b";
    j2->parent_ids = {"p"};
    j2->child_ids = {"c"};
    m.add_join(std::move(j1));
    m.add_join(std::move(j2));
    m.reduce_joins();
    CHECK(m.resolve_alias("a") == m.resolve_alias("b"));
    CHECK(m.find(m.resolve_alias("a")) != nullptr);
}

static void test_view_filter_hide_bridges_via_apply_hidden() {
    /* docs-source=provided style: both 100 options on canvas but hidden →
     * apply_hidden + reduce_joins (existing) bridges 090 → … → 110. */
    SopDefinition def;
    SopStep s090;
    s090.seq = 90;
    s090.variant = 'a';
    s090.role = SopRole::Code;
    s090.name = "write_api_docs";
    def.steps["090acode"] = s090;
    SopStep oa;
    oa.seq = 100;
    oa.variant = 'a';
    oa.role = SopRole::Chat;
    oa.name = "create_workflows";
    oa.parents = {"090a"};
    def.steps["100achat"] = oa;
    SopStep oz = oa;
    oz.variant = 'z';
    oz.role = SopRole::Code;
    oz.name = "create_workflows";
    def.steps["100zcode"] = oz;
    SopStep s110;
    s110.seq = 110;
    s110.variant = 'a';
    s110.role = SopRole::Code;
    s110.name = "add_route_smoke_tests";
    s110.parents = {"hub1"};
    def.steps["110acode"] = s110;
    SopJoinHub hub_def;
    hub_def.id = "hub1";
    hub_def.parents = {"100a", "100z"};
    def.join_hubs.push_back(hub_def);

    GraphModel m;
    place_step(m, "090acode", 90, 40, 70);
    place_step(m, "100achat", 100, 200, 40);
    place_step(m, "100zcode", 100, 200, 100, false);
    place_step(m, "110acode", 110, 400, 70);
    m.seed_hubs(def);
    m.find_join("hub1")->pos = {300, 70};
    m.bind_hub_io(def, {"090acode", "110acode"});
    m.apply_hidden(def, {"100achat", "100zcode"});
    m.reduce_joins();
    m.wire_edges(def);

    bool reach_110 = false;
    bool from_090 = false;
    for (const GraphEdge &e : m.edges()) {
        if (e.from_id == "090acode") {
            from_090 = true;
        }
        if (e.to_id == "110acode") {
            reach_110 = true;
        }
    }
    CHECK(from_090);
    CHECK(reach_110);
}

int main() {
    test_zwrap_enters_left();
    test_zwrap_fold_beside_endpoints();
    test_node_to_point_zwrap_five_fold();
    test_vertical_not_zwrap();
    test_bus_coalesce();
    test_bus_fork_enters_left();
    test_multiparent_io();
    test_lone_option_still_wires_to_hub();
    test_select_single_merge_exit();
    test_share_reduced_keeps_io();
    test_conjoin_hub_placeholder();
    test_hide_unrelated_preserves_hub_edges();
    test_hide_option_does_not_conjoin_hub();
    test_hide_all_options_one_placeholder();
    test_view_filter_hide_bridges_via_apply_hidden();
    test_alias_resolve();
    if (g_fails) {
        std::cerr << g_fails << " check(s) failed\n";
        return 1;
    }
    std::cout << "graph_test: ok\n";
    return 0;
}

/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */

#include "graph/graph_model.hpp"
#include "graph/graph_router.hpp"

#include <algorithm>
#include <climits>

namespace sopgraph {

void GraphModel::clear() {
    nodes_.clear();
    edges_.clear();
    alias_.clear();
    by_id_.clear();
}

void GraphModel::index_rebuild() {
    by_id_.clear();
    for (auto &n : nodes_) {
        if (n) {
            by_id_[n->id] = n.get();
        }
    }
}

GraphNode *GraphModel::find(const std::string &id) {
    const std::string rid = resolve_alias(id);
    const auto it = by_id_.find(rid);
    return it == by_id_.end() ? nullptr : it->second;
}
const GraphNode *GraphModel::find(const std::string &id) const {
    const std::string rid = resolve_alias(id);
    const auto it = by_id_.find(rid);
    return it == by_id_.end() ? nullptr : it->second;
}
StepNode *GraphModel::find_step(const std::string &id) { return as_step(find(id)); }
const StepNode *GraphModel::find_step(const std::string &id) const { return as_step(find(id)); }
JoinNode *GraphModel::find_join(const std::string &id) { return as_join(find(id)); }
const JoinNode *GraphModel::find_join(const std::string &id) const { return as_join(find(id)); }

StepNode *GraphModel::add_step(std::unique_ptr<StepNode> n) {
    StepNode *p = n.get();
    if (!n->id.empty()) {
        /* ok */
    } else {
        n->id = n->step_id;
    }
    if (n->step_id.empty()) {
        n->step_id = n->id;
    }
    nodes_.push_back(std::move(n));
    by_id_[p->id] = p;
    return p;
}

JoinNode *GraphModel::add_join(std::unique_ptr<JoinNode> n) {
    JoinNode *p = n.get();
    nodes_.push_back(std::move(n));
    by_id_[p->id] = p;
    return p;
}

std::string GraphModel::resolve_alias(const std::string &id) const {
    std::string cur = id;
    for (int guard = 0; guard < 64; guard++) {
        const auto it = alias_.find(cur);
        if (it == alias_.end() || it->second == cur) {
            return cur;
        }
        cur = it->second;
    }
    return cur;
}

std::vector<StepNode *> GraphModel::visible_steps() {
    std::vector<StepNode *> out;
    for (auto &n : nodes_) {
        if (StepNode *s = as_step(n.get())) {
            if (!s->hidden) {
                out.push_back(s);
            }
        }
    }
    return out;
}

std::vector<JoinNode *> GraphModel::joins() {
    std::vector<JoinNode *> out;
    for (auto &n : nodes_) {
        if (JoinNode *j = as_join(n.get())) {
            out.push_back(j);
        }
    }
    return out;
}

void GraphModel::seed_hubs(const SopDefinition &def) {
    for (const SopJoinHub &hub : def.join_hubs) {
        auto j = std::make_unique<JoinNode>();
        j->id = hub.id;
        j->join_kind = JoinKind::MultiParent;
        j->size = GraphSize(kHubColW, kHubColW);
        add_join(std::move(j));
    }
}

void GraphModel::bind_hub_io(const SopDefinition &def, const std::set<std::string> &active_path) {
    for (JoinNode *j : joins()) {
        if (j->join_kind != JoinKind::MultiParent) {
            continue;
        }
        j->parent_ids.clear();
        j->child_ids.clear();
        j->member_ids.clear();
        for (const SopJoinHub &hub : def.join_hubs) {
            if (hub.id != j->id) {
                continue;
            }
            for (const std::string &ps : hub.parents) {
                const std::string pid = find_step_id_by_short(def, ps);
                if (!pid.empty()) {
                    j->parent_ids.push_back(pid);
                }
            }
        }
        for (const auto &kv : def.steps) {
            if (!kv.second.parents.empty() && kv.second.parents.front() == j->id) {
                j->child_ids.push_back(kv.first);
            }
        }
        j->on_active_path = false;
        for (const std::string &pid : j->parent_ids) {
            if (active_path.count(pid)) {
                j->on_active_path = true;
                break;
            }
        }
    }
}

void GraphModel::apply_hidden(const SopDefinition &def, const std::set<std::string> &hidden) {
    /* Drop previous placeholders (keep MultiParent / reduced rebuilt after). */
    {
        std::vector<std::unique_ptr<GraphNode>> kept;
        for (auto &n : nodes_) {
            JoinNode *j = as_join(n.get());
            if (j && j->join_kind == JoinKind::Placeholder) {
                continue;
            }
            if (j && (j->join_kind == JoinKind::ShareReduced || j->join_kind == JoinKind::ConJoin)) {
                continue; /* rebuild via reduce after placeholders */
            }
            kept.push_back(std::move(n));
        }
        nodes_.swap(kept);
        /* Expand any remaining reduced? We dropped Share/Con — MultiParent remain. */
        index_rebuild();
        alias_.clear();
    }

    for (auto &n : nodes_) {
        if (StepNode *s = as_step(n.get())) {
            s->hidden = hidden.count(s->step_id) > 0;
        }
    }
    if (hidden.empty()) {
        return;
    }

    std::set<std::string> seen;
    int ph_n = 0;
    for (const std::string &seed : hidden) {
        if (seen.count(seed) || !find_step(seed)) {
            continue;
        }
        std::vector<std::string> comp;
        std::vector<std::string> stack{seed};
        while (!stack.empty()) {
            const std::string cur = stack.back();
            stack.pop_back();
            if (!seen.insert(cur).second) {
                continue;
            }
            comp.push_back(cur);
            const auto sit = def.steps.find(cur);
            if (sit == def.steps.end()) {
                continue;
            }
            for (const std::string &ps : sit->second.parents) {
                if (ps.rfind("hub", 0) == 0) {
                    continue;
                }
                const std::string pid = find_step_id_by_short(def, ps);
                if (!pid.empty() && hidden.count(pid) && !seen.count(pid)) {
                    stack.push_back(pid);
                }
            }
            for (const auto &kv : def.steps) {
                if (kv.second.parents.empty()) {
                    continue;
                }
                const std::string &ps = kv.second.parents.front();
                const std::string pid = (ps.rfind("hub", 0) == 0) ? "" : find_step_id_by_short(def, ps);
                if ((pid == cur || ps == cur) && hidden.count(kv.first) && !seen.count(kv.first)) {
                    stack.push_back(kv.first);
                }
            }
            /* Same-seq options group: all hidden options collapse as one component
             * (so reduce can share-reduce rather than leave twin placeholders). */
            const auto git = def.branch_groups.find(sit->second.seq);
            if (git != def.branch_groups.end() && git->second.step_ids.size() > 1) {
                for (const std::string &oid : git->second.step_ids) {
                    if (hidden.count(oid) && !seen.count(oid)) {
                        stack.push_back(oid);
                    }
                }
            }
        }
        std::sort(comp.begin(), comp.end());
        auto ph = std::make_unique<JoinNode>();
        ph_n++;
        ph->id = "ph" + std::to_string(ph_n);
        ph->join_kind = JoinKind::Placeholder;
        ph->member_ids = comp;
        ph->size = GraphSize(kHubColW, kHubColW);
        int sum_x = 0;
        int sum_y = 0;
        int n_pos = 0;
        std::string titles;
        bool any_active = false;
        for (const std::string &mid : comp) {
            if (StepNode *s = find_step(mid)) {
                sum_x += s->pos.x + s->size.x / 2;
                sum_y += s->pos.y + s->size.y / 2;
                n_pos++;
                any_active = any_active || s->on_active_path;
                if (!titles.empty()) {
                    titles += "\n";
                }
                titles += s->title_text;
            }
        }
        ph->title_text = titles;
        ph->on_active_path = any_active;
        if (n_pos > 0) {
            ph->pos = GraphPoint(sum_x / n_pos - ph->size.x / 2, sum_y / n_pos - ph->size.y / 2);
        }
        for (const std::string &mid : comp) {
            const auto sit = def.steps.find(mid);
            if (sit == def.steps.end()) {
                continue;
            }
            for (const std::string &ps : sit->second.parents) {
                if (ps.rfind("hub", 0) == 0) {
                    ph->parent_ids.push_back(ps);
                    continue;
                }
                const std::string pid = find_step_id_by_short(def, ps);
                if (!pid.empty() && !hidden.count(pid)) {
                    ph->parent_ids.push_back(pid);
                }
            }
            for (const auto &kv : def.steps) {
                if (kv.second.parents.empty()) {
                    continue;
                }
                const std::string &ps = kv.second.parents.front();
                const std::string pid = (ps.rfind("hub", 0) == 0) ? "" : find_step_id_by_short(def, ps);
                if ((pid == mid || ps == mid) && !hidden.count(kv.first)) {
                    ph->child_ids.push_back(kv.first);
                }
            }
        }
        std::sort(ph->parent_ids.begin(), ph->parent_ids.end());
        ph->parent_ids.erase(std::unique(ph->parent_ids.begin(), ph->parent_ids.end()), ph->parent_ids.end());
        std::sort(ph->child_ids.begin(), ph->child_ids.end());
        ph->child_ids.erase(std::unique(ph->child_ids.begin(), ph->child_ids.end()), ph->child_ids.end());

        /* Rewire other joins that listed hidden members as parents/children → ph. */
        const std::string ph_id = ph->id;
        for (JoinNode *other : joins()) {
            bool touched = false;
            for (std::string &p : other->parent_ids) {
                if (std::find(comp.begin(), comp.end(), p) != comp.end()) {
                    p = ph_id;
                    touched = true;
                }
            }
            for (std::string &c : other->child_ids) {
                if (std::find(comp.begin(), comp.end(), c) != comp.end()) {
                    c = ph_id;
                    touched = true;
                }
            }
            if (touched) {
                std::sort(other->parent_ids.begin(), other->parent_ids.end());
                other->parent_ids.erase(std::unique(other->parent_ids.begin(), other->parent_ids.end()),
                                       other->parent_ids.end());
                std::sort(other->child_ids.begin(), other->child_ids.end());
                other->child_ids.erase(std::unique(other->child_ids.begin(), other->child_ids.end()),
                                      other->child_ids.end());
                /* Do NOT push `other` into ph->child_ids when we only rewrote
                 * other.parent_ids (e.g. hide an option that feeds a hub). That
                 * would make ph→hub look like a join chain and wrongly con-join.
                 * Hub.parent_ids already names ph; join I/O draws ph→hub from there.
                 * Chain con-join still works when other.child_ids was rewritten to ph
                 * (hub → hidden-step → …). */
            }
        }
        std::sort(ph->child_ids.begin(), ph->child_ids.end());
        ph->child_ids.erase(std::unique(ph->child_ids.begin(), ph->child_ids.end()), ph->child_ids.end());
        add_join(std::move(ph));
    }
}

void GraphModel::reduce_joins() {
    auto same_set = [](std::vector<std::string> a, std::vector<std::string> b) {
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        return a == b;
    };
    auto refs = [](const std::vector<std::string> &ids, const std::string &x) {
        return std::find(ids.begin(), ids.end(), x) != ids.end();
    };
    /* Con-join only along a real join→join chain: one's child list names the
     * other (or a member of a placeholder that is the other's child). Being a
     * hub *parent* of an option member is NOT a chain — hide(option) must not
     * swallow the following multi-parent hub. */
    auto directly_connected = [&](const JoinNode &a, const JoinNode &b) {
        if (refs(a.child_ids, b.id) || refs(b.child_ids, a.id)) {
            return true;
        }
        for (const std::string &m : b.member_ids) {
            if (refs(a.child_ids, m)) {
                return true;
            }
        }
        for (const std::string &m : a.member_ids) {
            if (refs(b.child_ids, m)) {
                return true;
            }
        }
        return false;
    };

    bool changed = true;
    while (changed) {
        changed = false;
        auto js = joins();
        for (size_t i = 0; i < js.size() && !changed; i++) {
            for (size_t j = i + 1; j < js.size(); j++) {
                JoinNode *a = js[i];
                JoinNode *b = js[j];
                /* Share when I/O sets match. Children may be empty (e.g. twin
                 * option placeholders that only feed a hub via hub.parent_ids). */
                const bool share = same_set(a->parent_ids, b->parent_ids) && same_set(a->child_ids, b->child_ids) &&
                                   (!a->parent_ids.empty() || !a->child_ids.empty());
                const bool chain = !share && directly_connected(*a, *b);
                if (!share && !chain) {
                    continue;
                }

                auto merged = std::make_unique<JoinNode>();
                merged->id = a->id + "+" + b->id;
                merged->join_kind = share ? JoinKind::ShareReduced : JoinKind::ConJoin;
                merged->size = a->size;
                merged->inner.emplace_back(static_cast<JoinNode *>(a->clone()));
                merged->inner.emplace_back(static_cast<JoinNode *>(b->clone()));
                merged->member_ids = a->member_ids;
                merged->member_ids.insert(merged->member_ids.end(), b->member_ids.begin(), b->member_ids.end());
                if (!a->title_text.empty() && !b->title_text.empty()) {
                    merged->title_text = a->title_text + "\n" + b->title_text;
                } else {
                    merged->title_text = a->title_text.empty() ? b->title_text : a->title_text;
                }
                auto strip = [](std::vector<std::string> &ids, const std::string &x) {
                    ids.erase(std::remove(ids.begin(), ids.end(), x), ids.end());
                };
                auto uniq = [](std::vector<std::string> &ids) {
                    std::sort(ids.begin(), ids.end());
                    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
                };
                if (share) {
                    merged->parent_ids = a->parent_ids;
                    merged->child_ids = a->child_ids;
                } else {
                    merged->parent_ids = a->parent_ids;
                    merged->parent_ids.insert(merged->parent_ids.end(), b->parent_ids.begin(), b->parent_ids.end());
                    merged->child_ids = a->child_ids;
                    merged->child_ids.insert(merged->child_ids.end(), b->child_ids.begin(), b->child_ids.end());
                    strip(merged->parent_ids, a->id);
                    strip(merged->parent_ids, b->id);
                    strip(merged->child_ids, a->id);
                    strip(merged->child_ids, b->id);
                    for (const std::string &m : merged->member_ids) {
                        strip(merged->parent_ids, m);
                        strip(merged->child_ids, m);
                    }
                    uniq(merged->parent_ids);
                    uniq(merged->child_ids);
                }
                uniq(merged->member_ids);
                merged->pos = GraphPoint((a->pos.x + b->pos.x) / 2, (a->pos.y + b->pos.y) / 2);
                merged->on_active_path = a->on_active_path || b->on_active_path;
                merged->selected = a->selected || b->selected;

                const std::string aid = a->id;
                const std::string bid = b->id;
                alias_[aid] = merged->id;
                alias_[bid] = merged->id;

                /* Remove a and b from nodes_, add merged. */
                std::vector<std::unique_ptr<GraphNode>> kept;
                for (auto &n : nodes_) {
                    if (n.get() == a || n.get() == b) {
                        continue;
                    }
                    kept.push_back(std::move(n));
                }
                nodes_.swap(kept);
                JoinNode *mp = add_join(std::move(merged));
                for (JoinNode *other : joins()) {
                    if (other == mp) {
                        continue;
                    }
                    for (std::string &p : other->parent_ids) {
                        if (p == aid || p == bid) {
                            p = mp->id;
                        }
                    }
                    for (std::string &c : other->child_ids) {
                        if (c == aid || c == bid) {
                            c = mp->id;
                        }
                    }
                }
                changed = true;
                break;
            }
        }
    }
    index_rebuild();
}

bool GraphModel::add_edge_unique(GraphEdge e) {
    const std::string k = e.key();
    for (const GraphEdge &ex : edges_) {
        if (ex.key() == k) {
            return false;
        }
    }
    edges_.push_back(std::move(e));
    return true;
}

void GraphModel::route_edge(GraphEdge &e) {
    const GraphNode *from = find(e.from_id);
    const GraphNode *to = find(e.to_id);
    if (!from || !to) {
        /* Virtual merge ports use synthetic ids "merge:<seq>:L/R" — handled by caller. */
        return;
    }
    e.points = route_node_to_node(from->pos, from->size, to->pos, to->size);
}

void GraphModel::wire_edges(const SopDefinition &def) {
    edges_.clear();

    /* Member → join map for hidden steps. */
    std::map<std::string, JoinNode *> by_member;
    for (JoinNode *j : joins()) {
        for (const std::string &m : j->member_ids) {
            by_member[m] = j;
        }
    }

    auto endpoint = [&](const std::string &raw, bool *is_join) -> GraphNode * {
        *is_join = false;
        if (GraphNode *n = find(raw)) {
            *is_join = n->node_kind() == NodeKind::Join;
            return n;
        }
        const auto mit = by_member.find(raw);
        if (mit != by_member.end()) {
            *is_join = true;
            return mit->second;
        }
        const std::string pid = find_step_id_by_short(def, raw);
        if (!pid.empty()) {
            if (GraphNode *n = find(pid)) {
                *is_join = n->node_kind() == NodeKind::Join;
                return n;
            }
            const auto mit2 = by_member.find(pid);
            if (mit2 != by_member.end()) {
                *is_join = true;
                return mit2->second;
            }
        }
        return nullptr;
    };

    /* Options groups: same seq with multiple variants (a/z/…) from filenames. */
    std::set<std::string> option_ids;
    struct OptionsGroup {
        int seq = 0;
        std::vector<StepNode *> options;
        GraphPoint merge_left;
        GraphPoint merge_right;
        bool fed_by_join = false;
        std::set<std::string> pred_ids; /* non-join predecessors */
    };
    std::vector<OptionsGroup> option_groups;

    for (const auto &kv : def.branch_groups) {
        if (kv.second.kind == SopBranchKind::None || kv.second.step_ids.size() <= 1) {
            continue;
        }
        OptionsGroup g;
        g.seq = kv.first;
        int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
        for (const std::string &id : kv.second.step_ids) {
            StepNode *s = find_step(id);
            if (!s || s->hidden) {
                continue;
            }
            g.options.push_back(s);
            left = std::min(left, s->pos.x);
            top = std::min(top, s->pos.y);
            right = std::max(right, s->pos.x + s->size.x);
            bottom = std::max(bottom, s->pos.y + s->size.y);
        }
        /* Only a real multi-option fan marks option_ids. A lone visible variant
         * (other alts excluded/hidden) must still get a direct step→hub edge;
         * inserting into option_ids here used to skip that edge and leave a gap
         * before the hub disc. */
        if (g.options.size() <= 1) {
            continue;
        }
        for (StepNode *s : g.options) {
            option_ids.insert(s->step_id);
        }
        const GraphRect box(left - kColBoxPad, top - kColBoxPad, (right - left) + 2 * kColBoxPad,
                            (bottom - top) + 2 * kColBoxPad);
        g.merge_left = {box.x, box.y + box.h / 2};
        g.merge_right = {box.right(), box.y + box.h / 2};

        for (StepNode *s : g.options) {
            const auto sit = def.steps.find(s->step_id);
            if (sit == def.steps.end() || sit->second.parents.empty()) {
                continue;
            }
            bool is_j = false;
            GraphNode *pred = endpoint(sit->second.parents.front(), &is_j);
            if (pred && is_j) {
                g.fed_by_join = true;
            } else if (pred && !is_j) {
                g.pred_ids.insert(pred->id);
            }
        }
        option_groups.push_back(g);
    }

    /* Edge lit only when neither endpoint is grayed (excluded step / inactive join). */
    auto endpoint_lit = [](const GraphNode *n) -> bool {
        if (!n) {
            return false;
        }
        if (const StepNode *s = as_step(n)) {
            return s->included;
        }
        if (const JoinNode *j = as_join(n)) {
            return j->on_active_path;
        }
        return false;
    };
    auto edge_lit = [&](const GraphNode *a, const GraphNode *b) {
        return endpoint_lit(a) && endpoint_lit(b);
    };

    /* 1) Join I/O */
    for (JoinNode *j : joins()) {
        for (const std::string &pid : j->parent_ids) {
            /* Options feed the join only via merge exit — skip per-option edges. */
            if (option_ids.count(pid)) {
                continue;
            }
            bool is_j = false;
            GraphNode *from = endpoint(pid, &is_j);
            if (!from) {
                continue;
            }
            /* Skip hidden steps */
            if (StepNode *s = as_step(from)) {
                if (s->hidden) {
                    continue;
                }
            }
            GraphEdge e;
            e.from_id = from->id;
            e.to_id = j->id;
            e.on_active_path = edge_lit(from, j);
            e.is_fork = !e.on_active_path;
            e.show_arrow = false;
            e.points = route_node_to_node(from->pos, from->size, j->pos, j->size);
            add_edge_unique(std::move(e));
        }
        for (const std::string &cid : j->child_ids) {
            bool is_j = false;
            GraphNode *to = endpoint(cid, &is_j);
            if (!to) {
                continue;
            }
            if (StepNode *s = as_step(to)) {
                if (s->hidden) {
                    continue;
                }
            }
            GraphEdge e;
            e.from_id = j->id;
            e.to_id = to->id;
            e.on_active_path = edge_lit(j, to);
            e.is_fork = !e.on_active_path;
            e.show_arrow = true;
            e.points = route_node_to_node(j->pos, j->size, to->pos, to->size);
            add_edge_unique(std::move(e));
        }
    }

    /* 2) Options group: pred → merge-L → options → merge-R → successors (no per-option duplicates). */
    for (const OptionsGroup &g : option_groups) {
        bool any_opt_lit = false;
        for (StepNode *s : g.options) {
            any_opt_lit = any_opt_lit || s->included;
        }
        if (!g.fed_by_join) {
            for (const std::string &pid : g.pred_ids) {
                GraphNode *from = find(pid);
                if (!from) {
                    continue;
                }
                GraphEdge e;
                e.from_id = from->id;
                e.to_id = "merge:" + std::to_string(g.seq) + ":L";
                /* Shared bus: gray if pred grayed or all options grayed. */
                e.on_active_path = endpoint_lit(from) && any_opt_lit;
                e.is_fork = !e.on_active_path;
                e.show_arrow = false;
                e.points = route_node_to_point(from->pos, from->size, g.merge_left);
                add_edge_unique(std::move(e));
            }
            for (StepNode *s : g.options) {
                GraphEdge e;
                e.from_id = "merge:" + std::to_string(g.seq) + ":L";
                e.to_id = s->id;
                e.on_active_path = s->included;
                e.is_fork = !s->included;
                e.show_arrow = true; /* entry arrow into each option node */
                e.points = route_hub_to_port(g.merge_left, s->left_port(), true);
                add_edge_unique(std::move(e));
            }
        }
        for (StepNode *s : g.options) {
            GraphEdge e;
            e.from_id = s->id;
            e.to_id = "merge:" + std::to_string(g.seq) + ":R";
            e.on_active_path = s->included;
            e.is_fork = !s->included;
            e.points = route_hub_to_port(g.merge_right, s->right_port(), false);
            add_edge_unique(std::move(e));
        }

        std::set<std::string> targets;
        for (StepNode *s : g.options) {
            for (JoinNode *j : joins()) {
                if (std::find(j->parent_ids.begin(), j->parent_ids.end(), s->step_id) != j->parent_ids.end()) {
                    targets.insert(j->id);
                }
            }
            for (StepNode *cand : visible_steps()) {
                if (option_ids.count(cand->step_id)) {
                    continue;
                }
                const auto sit = def.steps.find(cand->step_id);
                if (sit == def.steps.end() || sit->second.parents.empty()) {
                    continue;
                }
                const std::string &ps = sit->second.parents.front();
                if (find_join(ps)) {
                    continue;
                }
                const std::string pid = find_step_id_by_short(def, ps);
                if (pid == s->step_id) {
                    targets.insert(cand->id);
                }
            }
        }
        for (const std::string &tid : targets) {
            GraphNode *to = find(tid);
            if (!to) {
                continue;
            }
            GraphEdge e;
            e.from_id = "merge:" + std::to_string(g.seq) + ":R";
            e.to_id = tid;
            e.on_active_path = any_opt_lit && endpoint_lit(to);
            e.is_fork = !e.on_active_path;
            e.show_arrow = true;
            e.points = route_point_to_node(g.merge_right, to->pos, to->size);
            add_edge_unique(std::move(e));
        }
    }

    /* 3) Direct step → step (skip joins, option nodes, and option predecessors). */
    for (StepNode *node : visible_steps()) {
        if (option_ids.count(node->step_id)) {
            continue; /* inbound via options enter/fan-in */
        }
        const auto sit = def.steps.find(node->step_id);
        if (sit == def.steps.end() || sit->second.parents.empty()) {
            continue;
        }
        const std::string &ps = sit->second.parents.front();
        if (find_join(ps) || by_member.count(node->step_id)) {
            continue;
        }
        const std::string pid = find_step_id_by_short(def, ps);
        if (pid.empty() || by_member.count(pid) || option_ids.count(pid)) {
            continue;
        }
        StepNode *from = find_step(pid);
        if (!from || from->hidden) {
            continue;
        }
        GraphEdge e;
        e.from_id = from->id;
        e.to_id = node->id;
        e.on_active_path = edge_lit(from, node);
        e.is_fork = !e.on_active_path;
        e.show_arrow = true;
        e.points = route_node_to_node(from->pos, from->size, node->pos, node->size);
        add_edge_unique(std::move(e));
    }

    coalesce_zwrap_buses(edges_);
}

void GraphModel::adjust_multi_parent_hubs() {
    for (JoinNode *join : joins()) {
        if (join->join_kind != JoinKind::MultiParent && join->join_kind != JoinKind::ShareReduced &&
            join->join_kind != JoinKind::ConJoin) {
            continue;
        }
        int max_right = INT_MIN;
        int top = INT_MAX;
        int bottom = INT_MIN;
        int n = 0;
        for (const std::string &pid : join->parent_ids) {
            if (StepNode *s = find_step(pid)) {
                if (s->hidden) {
                    continue;
                }
                max_right = std::max(max_right, s->pos.x + s->size.x);
                top = std::min(top, s->pos.y);
                bottom = std::max(bottom, s->pos.y + s->size.y);
                n++;
                continue;
            }
            if (JoinNode *other = find_join(pid)) {
                if (other == join) {
                    continue;
                }
                max_right = std::max(max_right, other->pos.x + other->size.x);
                top = std::min(top, other->pos.y);
                bottom = std::max(bottom, other->pos.y + other->size.y);
                n++;
            }
        }
        if (n == 0 || max_right == INT_MIN) {
            continue;
        }
        join->pos.x = max_right + kHubGap;
        join->pos.y = (top + bottom) / 2 - join->size.y / 2;
    }
}

} /* namespace sopgraph */

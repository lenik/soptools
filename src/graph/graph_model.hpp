/*
 * Copyright (C) 2026 Lenik <soptools@bodz.net>
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
 */
#ifndef GRAPH_GRAPH_MODEL_HPP
#define GRAPH_GRAPH_MODEL_HPP

#include "graph/graph_edge.hpp"
#include "graph/graph_node.hpp"
#include "model/model.hpp"

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace sopgraph {

class GraphModel {
public:
    void clear();

    /* --- node ownership --- */
    const std::vector<std::unique_ptr<GraphNode>> &nodes() const { return nodes_; }
    const std::vector<GraphEdge> &edges() const { return edges_; }
    std::map<std::string, std::string> &aliases() { return alias_; }
    const std::map<std::string, std::string> &aliases() const { return alias_; }

    GraphNode *find(const std::string &id);
    const GraphNode *find(const std::string &id) const;
    StepNode *find_step(const std::string &id);
    const StepNode *find_step(const std::string &id) const;
    JoinNode *find_join(const std::string &id);
    const JoinNode *find_join(const std::string &id) const;

    StepNode *add_step(std::unique_ptr<StepNode> n);
    JoinNode *add_join(std::unique_ptr<JoinNode> n);

    std::string resolve_alias(const std::string &id) const;

    /* Seed MultiParent joins from definition hubs (positions left at 0 until layout). */
    void seed_hubs(const SopDefinition &def);

    /* Fill MultiParent parent/child from definition; mark active from path set. */
    void bind_hub_io(const SopDefinition &def, const std::set<std::string> &active_path);

    /* Create Placeholder joins for hidden connected components; hide StepNodes. */
    void apply_hidden(const SopDefinition &def, const std::set<std::string> &hidden);

    /* ShareReduced / ConJoin collapse. */
    void reduce_joins();

    /* Deterministic edge wiring + routing + Z-wrap bus coalesce. */
    void wire_edges(const SopDefinition &def);

    /* Design-drag: hub just right of parents with kHubGap, vertically centered. */
    void adjust_multi_parent_hubs();

    /* Visible (non-hidden) steps. */
    std::vector<StepNode *> visible_steps();
    std::vector<JoinNode *> joins();

private:
    std::vector<std::unique_ptr<GraphNode>> nodes_;
    std::vector<GraphEdge> edges_;
    std::map<std::string, std::string> alias_;

    void index_rebuild();
    std::map<std::string, GraphNode *> by_id_;

    bool add_edge_unique(GraphEdge e);
    void route_edge(GraphEdge &e);
};

} /* namespace sopgraph */

#endif /* GRAPH_GRAPH_MODEL_HPP */

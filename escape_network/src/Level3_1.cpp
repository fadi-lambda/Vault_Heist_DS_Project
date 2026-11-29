#include "Level3_1.h"
#include "UnionFind.h"

#include <cmath>

namespace EscapeNetwork {

bool Level3_1::loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err) {
    LevelManager manager;
    return manager.loadLevelById(LEVEL_ID, outGraph, outMeta, err);
}

TunnelPlanReport Level3_1::computeTunnelPlan(const Graph& graph) {
    TunnelPlanReport report;
    const KruskalResult result = kruskal(graph);
    report.mstEdges = result.mstEdges;
    report.graphDisconnected = result.graphDisconnected;
    for (const Edge& e : result.mstEdges) {
        report.totalWeight += e.weight;
    }
    return report;
}

bool Level3_1::verifyPlayerSelection(const Graph& graph, const std::vector<int>& edgeIds) {
    const int n = graph.getVertexCount();
    if (n == 0 || static_cast<int>(edgeIds.size()) != n - 1) {
        return false;
    }
    const TunnelPlanReport optimal = computeTunnelPlan(graph);
    if (optimal.graphDisconnected) {
        return false;
    }

    UnionFind uf(n);
    std::vector<bool> used(graph.getEdgeCount(), false);
    double total = 0.0;
    for (int id : edgeIds) {
        const Edge* e = graph.getEdge(id);
        if (!e || id < 0 || id >= static_cast<int>(used.size()) || used[id]) {
            return false;
        }
        used[id] = true;
        if (!uf.unite(e->from, e->to)) {
            return false; // cycle or invalid endpoints
        }
        total += e->weight;
    }
    // n-1 acyclic edges over n vertices => spanning tree.
    return uf.getComponentCount() == 1 && std::fabs(total - optimal.totalWeight) < 1e-9;
}

} // namespace EscapeNetwork

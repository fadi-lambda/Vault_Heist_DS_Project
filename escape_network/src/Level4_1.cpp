#include "Level4_1.h"

namespace EscapeNetwork {

bool Level4_1::loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err) {
    LevelManager manager;
    return manager.loadLevelById(LEVEL_ID, outGraph, outMeta, err);
}

HeistScheduleReport Level4_1::computeSchedule(const Graph& graph) {
    HeistScheduleReport report;
    const TopoSortResult result = kahnTopoSort(graph);
    report.order = result.order;
    report.hasCycle = result.hasCycle;
    return report;
}

bool Level4_1::isValidTopologicalOrder(const Graph& graph, const std::vector<int>& order) {
    const int n = graph.getVertexCount();
    if (static_cast<int>(order.size()) != n) {
        return false;
    }

    std::vector<int> position(n, -1);
    for (int i = 0; i < n; ++i) {
        const int v = order[i];
        if (v < 0 || v >= n || position[v] != -1) {
            return false; // out of range or duplicate vertex
        }
        position[v] = i;
    }

    for (const Edge& e : graph.getEdges()) {
        if (!e.directed) {
            return false; // topological ordering is only defined for directed graphs
        }
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to)) {
            return false;
        }
        if (position[e.from] >= position[e.to]) {
            return false; // prerequisite violation or self-loop
        }
    }
    return true;
}

} // namespace EscapeNetwork

#include "Level4_2.h"

namespace EscapeNetwork {

bool Level4_2::loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err) {
    LevelManager manager;
    return manager.loadLevelById(LEVEL_ID, outGraph, outMeta, err);
}

CrewAssignmentReport Level4_2::checkCrewAssignment(const Graph& graph) {
    CrewAssignmentReport report;
    const BipartiteResult result = checkBipartite(graph);
    report.isBipartite = result.isBipartite;
    report.color = result.color;
    return report;
}

bool Level4_2::verifyCrewSplit(const Graph& graph, const std::vector<int>& assignment) {
    const int n = graph.getVertexCount();
    if (static_cast<int>(assignment.size()) != n) {
        return false;
    }

    for (int i = 0; i < n; ++i) {
        if (assignment[i] != 0 && assignment[i] != 1) {
            return false;
        }
    }

    for (const Edge& e : graph.getEdges()) {
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to)) {
            return false;
        }
        if (assignment[e.from] == assignment[e.to]) {
            return false; // adjacent operatives in the same group (or self-loop)
        }
    }
    return true;
}

} // namespace EscapeNetwork

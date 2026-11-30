#include "Level4_2.h"

namespace EscapeNetwork {

bool Level4_2::loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err) {
    LevelManager manager;
    return manager.loadLevelById(LEVEL_ID, outGraph, outMeta, err);
}

CrewAssignmentReport Level4_2::computeCrewAssignment(const Graph& graph) {
    CrewAssignmentReport report;
    const int n = graph.getVertexCount();
    report.vertexCount = (n <= CrewAssignmentReport::MAX_VERTICES)
        ? n
        : CrewAssignmentReport::MAX_VERTICES;
    report.isBipartite = bipartiteCheck(
        graph,
        report.colors,
        CrewAssignmentReport::MAX_VERTICES,
        report.conflictU,
        report.conflictV);
    return report;
}

bool Level4_2::verifyPlayerColoring(const Graph& graph, const int* colors, int count) {
    const int n = graph.getVertexCount();
    if (n == 0) return count == 0;
    if (!colors || count != n) return false;

    for (int i = 0; i < n; ++i) {
        if (colors[i] != 0 && colors[i] != 1) return false;
    }

    const int eCount = graph.getEdgeCount();
    for (int i = 0; i < eCount; ++i) {
        const Edge* e = graph.getEdge(i);
        if (!e) return false;
        if (e->from < 0 || e->from >= n || e->to < 0 || e->to >= n) return false;
        if (colors[e->from] == colors[e->to]) return false;
    }
    return true;
}

} // namespace EscapeNetwork

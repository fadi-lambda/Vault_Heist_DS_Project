#include "Level4_2.h"

namespace EscapeNetwork {

bool Level4_2::loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err) {
    LevelManager manager;
    return manager.loadLevelById(LEVEL_ID, outGraph, outMeta, err);
}

<<<<<<< HEAD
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
=======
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
>>>>>>> 21a5ef9fa4d366c54adf5370ef12aa2ba401e4f4
    }
    return true;
}

} // namespace EscapeNetwork

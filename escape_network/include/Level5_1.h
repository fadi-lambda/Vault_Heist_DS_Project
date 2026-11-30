#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>
#include <vector>

namespace EscapeNetwork {

// Act 5 Mission 1 -- "Find the Weak Point".
// Uses Tarjan's DFS discovery/low-link values on the predefined escape network
// (level_5_1.json) to identify all critical bridges and articulation points.
// Pure logic; no SFML dependency.
struct WeakPointReport {
    std::vector<Edge> bridges;
    std::vector<int> articulationPoints;
};

class Level5_1 {
public:
    static const int LEVEL_ID = 51;

    // Loads the predefined level_5_1.json graph.
    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static WeakPointReport analyzeWeakPoints(const Graph& graph);

    // True if `bridgeEdgeIds` matches the exact set of bridges (order-independent,
    // no duplicates) and `articulationVertexIds` matches the exact set of
    // articulation points (order-independent, no duplicates).
    static bool verifyWeakPoints(const Graph& graph,
                                 const std::vector<int>& bridgeEdgeIds,
                                 const std::vector<int>& articulationVertexIds);
};

} // namespace EscapeNetwork

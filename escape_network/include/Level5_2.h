#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>
#include <vector>

namespace EscapeNetwork {

// Act 5 Mission 2 -- "Escape Capacity".
// Uses Edmonds-Karp maximum flow on a directed capacity network (level_5_2.json)
// and verifies max-flow / min-cut equality. Pure logic; no SFML dependency.
struct EscapeCapacityReport {
    double maxFlowValue = 0.0;
    std::vector<Edge> minCutEdges;
};

class Level5_2 {
public:
    static const int LEVEL_ID = 52;
    static const int DEFAULT_SOURCE_VERTEX = 0;
    static const int DEFAULT_TARGET_VERTEX = 5;

    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static EscapeCapacityReport computeEscapeCapacity(const Graph& graph,
                                                      int sourceVertexId = DEFAULT_SOURCE_VERTEX,
                                                      int sinkVertexId = DEFAULT_TARGET_VERTEX);

    // Verifies player's reported max-flow value (and optional min-cut edge IDs).
    static bool verifyEscapeCapacity(const Graph& graph,
                                     int sourceVertexId,
                                     int sinkVertexId,
                                     double playerMaxFlow,
                                     const std::vector<int>& playerCutEdgeIds = {});
};

} // namespace EscapeNetwork

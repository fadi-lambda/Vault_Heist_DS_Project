#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>
#include <vector>

namespace EscapeNetwork {

// Act 3 Mission 1 -- "Build the Tunnel".
// Uses Kruskal's MST + Union-Find on the predefined connected graph
// (level_3_1.json). Pure logic; no SFML dependency. Disconnected-graph
// behavior matches PrimResult (flag + spanning forest).
struct TunnelPlanReport {
    std::vector<Edge> mstEdges;
    double totalWeight = 0.0;
    bool graphDisconnected = false;
};

class Level3_1 {
public:
    static const int LEVEL_ID = 31;

    // Loads the predefined level_3_1.json graph.
    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static TunnelPlanReport computeTunnelPlan(const Graph& graph);

    // True if the player's chosen edge ids form a spanning tree (V-1 distinct,
    // valid edges, acyclic, connecting every vertex) whose total weight equals
    // the Kruskal MST weight. Always false on a disconnected graph.
    static bool verifyPlayerSelection(const Graph& graph, const std::vector<int>& edgeIds);
};

} // namespace EscapeNetwork

#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>
#include "Containers.h"

namespace EscapeNetwork {

// Act 1 Mission 2 -- "Scout the Districts".
// Wraps BFS/DFS + Graph::isConnected/getConnectedComponents/hasCycle into the
// mission's checks. Pure logic, no rendering.
struct ScoutReport {
    int startVertexId = -1;
    DynArray<int> bfsOrder;
    DynArray<int> dfsOrder;
    DynArray<int> unreachableVertexIds;          // not reachable from start
    DynArray<DynArray<int>> components;
    int componentCount = 0;
    bool connected = false;
    bool hasCycle = false;
};

class Level1_2 {
public:
    static const int LEVEL_ID = 12;
    static const int DEFAULT_START_VERTEX = 0;

    // Loads the predefined level_1_2.json graph.
    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static DynArray<int> runBfs(const Graph& graph, int startVertexId, DynArray<TraversalStep>& outSteps);
    static DynArray<int> runDfs(const Graph& graph, int startVertexId, DynArray<TraversalStep>& outSteps);

    static DynArray<int> getUnreachableFrom(const Graph& graph, int startVertexId);
    static ScoutReport scout(const Graph& graph, int startVertexId);

    // Mission checks (compare a player's answer to the ground truth).
    static bool verifyBfsOrder(const Graph& graph, int startVertexId, const DynArray<int>& answer);
    static bool verifyDfsOrder(const Graph& graph, int startVertexId, const DynArray<int>& answer);
    static bool verifyComponentCount(const Graph& graph, int answer);
    static bool verifyCycleAnswer(const Graph& graph, bool answer);
};

} // namespace EscapeNetwork

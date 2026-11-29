#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>
#include <vector>

namespace EscapeNetwork {

// Act 4 Mission 1 -- "Schedule the Heist".
// Uses Kahn's topological sort on the predefined dependency DAG (level_4_1.json).
// Pure logic; no SFML dependency. Multiple valid topological orders may exist,
// so validation checks DAG ordering invariants rather than exact-matching one order.
struct HeistScheduleReport {
    std::vector<int> order;
    bool hasCycle = false;
};

class Level4_1 {
public:
    static const int LEVEL_ID = 41;

    // Loads the predefined level_4_1.json graph.
    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static HeistScheduleReport computeSchedule(const Graph& graph);

    // True if `order` is a permutation of all vertices [0, V) such that for
    // every directed edge u -> v, u appears strictly before v in `order`.
    // Returns false if any edge in `graph` is undirected.
    static bool isValidTopologicalOrder(const Graph& graph, const std::vector<int>& order);
};

} // namespace EscapeNetwork

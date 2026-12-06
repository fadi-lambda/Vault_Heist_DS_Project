#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>
#include "Containers.h"

namespace EscapeNetwork {

// Act 4 Mission 2 -- "Crew Assignment".
// Uses BFS 2-coloring (bipartite check) on the predefined operative contact
// graph (level_4_2.json) to validate a 2-group crew split. Pure logic; no SFML.
struct CrewAssignmentReport {
    bool isBipartite = true;
    DynArray<int> color; // 0 = Team A, 1 = Team B, -1 = unassigned
};

class Level4_2 {
public:
    static const int LEVEL_ID = 42;

    // Loads the predefined level_4_2.json graph.
    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static CrewAssignmentReport checkCrewAssignment(const Graph& graph);

    // True if `assignment` assigns every vertex [0, V) to group 0 or 1 such
    // that no edge connects two vertices in the same group. Always false if
    // the graph is not bipartite or contains a self-loop.
    static bool verifyCrewSplit(const Graph& graph, const DynArray<int>& assignment);
};

} // namespace EscapeNetwork

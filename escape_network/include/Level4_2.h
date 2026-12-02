#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>
<<<<<<< HEAD

namespace EscapeNetwork {

// Act 4 Mission 2 -- "Crew Assignment" (Bipartite BFS Two-Colouring).
// Pure logic, zero SFML, no std::vector, no enum, no global variables.
struct CrewAssignmentReport {
    static const int MAX_VERTICES = 64;
    int colors[MAX_VERTICES];
    int vertexCount;
    bool isBipartite;
    int conflictU;
    int conflictV;

    CrewAssignmentReport()
        : vertexCount(0), isBipartite(true), conflictU(-1), conflictV(-1) {
        for (int i = 0; i < MAX_VERTICES; ++i) colors[i] = -1;
    }
=======
#include <vector>

namespace EscapeNetwork {

// Act 4 Mission 2 -- "Crew Assignment".
// Uses BFS 2-coloring (bipartite check) on the predefined operative contact
// graph (level_4_2.json) to validate a 2-group crew split. Pure logic; no SFML.
struct CrewAssignmentReport {
    bool isBipartite = true;
    std::vector<int> color; // 0 = Team A, 1 = Team B, -1 = unassigned
>>>>>>> 21a5ef9fa4d366c54adf5370ef12aa2ba401e4f4
};

class Level4_2 {
public:
    static const int LEVEL_ID = 42;

<<<<<<< HEAD
    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static CrewAssignmentReport computeCrewAssignment(const Graph& graph);

    static bool verifyPlayerColoring(const Graph& graph, const int* colors, int count);
=======
    // Loads the predefined level_4_2.json graph.
    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static CrewAssignmentReport checkCrewAssignment(const Graph& graph);

    // True if `assignment` assigns every vertex [0, V) to group 0 or 1 such
    // that no edge connects two vertices in the same group. Always false if
    // the graph is not bipartite or contains a self-loop.
    static bool verifyCrewSplit(const Graph& graph, const std::vector<int>& assignment);
>>>>>>> 21a5ef9fa4d366c54adf5370ef12aa2ba401e4f4
};

} // namespace EscapeNetwork

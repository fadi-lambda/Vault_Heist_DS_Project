#pragma once

#include "Graph.h"
#include "GraphAlgorithms.h"
#include "LevelManager.h"
#include <string>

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
};

class Level4_2 {
public:
    static const int LEVEL_ID = 42;

    static bool loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err);

    static CrewAssignmentReport computeCrewAssignment(const Graph& graph);

    static bool verifyPlayerColoring(const Graph& graph, const int* colors, int count);
};

} // namespace EscapeNetwork

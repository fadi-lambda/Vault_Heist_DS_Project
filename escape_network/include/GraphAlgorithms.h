#pragma once

#include "Graph.h"
#include <string>
#include <vector>

namespace EscapeNetwork {

// -----------------------------------------------------------------------------
// Traversal step state (feeds the step-by-step animation / StatePanel later).
// Deliberately simple: a snapshot of current / frontier / visited + a label.
// -----------------------------------------------------------------------------
struct TraversalStep {
    int currentVertexId = -1;              // vertex being processed (-1 = initial step)
    std::vector<int> frontierVertexIds;    // BFS: queue (front first) | DFS: stack (top first)
    std::vector<int> visitedVertexIds;     // vertices already processed, in visitation order
    std::string label;                     // human-readable description of the step
};

// Visitation order only.
std::vector<int> bfsOrder(const Graph& graph, int startVertexId);
std::vector<int> dfsOrder(const Graph& graph, int startVertexId);

// Visitation order + per-step snapshots (outSteps is cleared first).
std::vector<int> bfsOrder(const Graph& graph, int startVertexId, std::vector<TraversalStep>& outSteps);
std::vector<int> dfsOrder(const Graph& graph, int startVertexId, std::vector<TraversalStep>& outSteps);

// -----------------------------------------------------------------------------
// Dijkstra (binary heap, O((V + E) log V)).
// -----------------------------------------------------------------------------
struct DijkstraResult {
    std::vector<double> dist;        // +infinity for unreachable vertices
    std::vector<int> prev;           // -1 for source / unreachable vertices
    bool rejectedNegativeWeight = false;
};

// Scans every edge weight first; if any is negative, returns immediately with
// rejectedNegativeWeight = true and empty dist/prev (no partial run).
DijkstraResult dijkstra(const Graph& graph, int sourceVertexId);

// Rebuilds source -> target path from a DijkstraResult. Empty if unreachable,
// rejected, or target out of range.
std::vector<int> extractPath(const DijkstraResult& result, int targetVertexId);

// -----------------------------------------------------------------------------
// Bellman-Ford (O(V * E)). Negative edge weights are fully supported -- there is
// deliberately NO negative-weight rejection here (unlike Dijkstra).
// -----------------------------------------------------------------------------
struct BellmanFordResult {
    std::vector<double> dist;        // +infinity for unreachable vertices
    std::vector<int> prev;           // -1 for source / unreachable vertices
    bool hasNegativeCycleReachableFromSource = false;
};

// Runs V-1 relaxation passes, then one extra pass. If any vertex reachable
// from the source still improves in that extra pass, a negative cycle
// reachable from the source exists and the flag is set. Negative cycles that
// are NOT reachable from the source are never flagged (their vertices keep
// dist = +infinity and are never relaxed from). Edge weights are read-only.
BellmanFordResult bellmanFord(const Graph& graph, int sourceVertexId);

// Rebuilds source -> target path from a BellmanFordResult. Empty if the
// target is unreachable / out of range, or if a reachable negative cycle was
// detected (shortest paths are undefined in that case).
std::vector<int> extractPath(const BellmanFordResult& result, int targetVertexId);

// -----------------------------------------------------------------------------
// Prim's MST (binary heap, O(E log V)). Every edge is treated as undirected.
//
// DISCONNECTED-GRAPH BEHAVIOR (decided once; Kruskal MUST use the same rule):
//   graphDisconnected = true AND mstEdges holds the minimum spanning FOREST,
//   i.e. the union of one MST per connected component (V - C edges for C
//   components). For a connected graph graphDisconnected = false and mstEdges
//   holds exactly V - 1 edges. An empty graph yields no edges, flag false.
// -----------------------------------------------------------------------------
struct PrimResult {
    std::vector<Edge> mstEdges;      // in the order Prim added them
    bool graphDisconnected = false;
};

// Grows the tree from startVertexId first (if valid, otherwise vertex 0),
// then from each remaining unvisited vertex in id order to cover the forest.
PrimResult prim(const Graph& graph, int startVertexId = 0);

// -----------------------------------------------------------------------------
// Kruskal's MST (O(E log E) via edge sort + Union-Find). Every edge is treated
// as undirected; self-loops are ignored.
//
// DISCONNECTED-GRAPH BEHAVIOR (matches PrimResult exactly):
//   graphDisconnected = true AND mstEdges holds the minimum spanning FOREST
//   (V - C edges for C components). Connected graph -> graphDisconnected = false
//   and V - 1 edges. Empty graph -> no edges, flag false.
// -----------------------------------------------------------------------------
struct KruskalResult {
    std::vector<Edge> mstEdges;      // in the order Kruskal accepted them
    bool graphDisconnected = false;
};

KruskalResult kruskal(const Graph& graph);

// -----------------------------------------------------------------------------
// Kahn's Topological Sort (O(V + E), in-degree + queue).
//
// DIRECTED-ONLY & CYCLE BEHAVIOR:
//   - Works only on directed graphs. If any edge has directed == false, an
//     undirected edge violates the DAG assumption (equivalent to a 2-cycle),
//     so hasCycle = true and order is returned empty.
//   - If a directed cycle is detected (fewer than V vertices peeled when the
//     zero-in-degree queue empties), hasCycle = true and order is cleared
//     (returned empty) so callers never consume a partial ordering as valid.
// -----------------------------------------------------------------------------
struct TopoSortResult {
    std::vector<int> order;
    bool hasCycle = false;
};

TopoSortResult kahnTopoSort(const Graph& graph);

// -----------------------------------------------------------------------------
// Bipartite Check via BFS 2-Coloring (O(V + E)).
//
// DISCONNECTED-GRAPH BEHAVIOR:
//   Runs BFS 2-coloring across ALL connected components (not just vertex 0),
//   so every vertex v gets color[v] in {0, 1} (-1 only if unreached/unvisited).
//   If any edge connects two same-colored vertices, isBipartite = false while
//   still coloring all remaining reachable components.
// -----------------------------------------------------------------------------
struct BipartiteResult {
    bool isBipartite = true;
    std::vector<int> color;
};

BipartiteResult checkBipartite(const Graph& graph);

// -----------------------------------------------------------------------------
// Bridges & Articulation Points via DFS Low-Link Values (O(V + E)).
//
// HANDLES:
//   - Disconnected graphs: runs DFS from every unvisited vertex.
//   - Parallel edges: skips the parent edge by edge ID (not vertex ID).
//   - Root special case: a DFS root is an articulation point iff it has >= 2
//     DFS tree children.
// -----------------------------------------------------------------------------
struct BridgeArticulationResult {
    std::vector<Edge> bridges;
    std::vector<int> articulationPoints;
};

BridgeArticulationResult findBridgesAndArticulationPoints(const Graph& graph);

// -----------------------------------------------------------------------------
// Edmonds-Karp Maximum Flow (O(V * E^2), BFS augmenting paths on residual graph).
// Computes maxFlowValue from sourceVertexId to sinkVertexId and extracts the
// corresponding min-cut edges (original directed edges crossing reachable ->
// unreachable in the final residual graph).
// -----------------------------------------------------------------------------
struct MaxFlowResult {
    double maxFlowValue = 0.0;
    std::vector<Edge> minCutEdges;
};

MaxFlowResult edmondsKarp(const Graph& graph, int sourceVertexId, int sinkVertexId);

} // namespace EscapeNetwork

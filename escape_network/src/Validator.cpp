#include "Validator.h"
#include "Graph.h"
#include "UnionFind.h"
#include <cmath>

#include "Graph.h"
#include "Level1_1.h"
#include "Level1_2.h"
#include "Level2_1.h"
#include "Level2_2.h"
#include "Level3_1.h"
#include "Level3_2.h"
#include "Level4_1.h"
#include "Level4_2.h"
#include "Level5_1.h"
#include "Level5_2.h"
#include "ScoreManager.h"

namespace EscapeNetwork {

void Validator::configure(int levelId, int sourceVertexId, int targetVertexId, int mode) {
    activeLevelId_ = levelId;
    sourceVertexId_ = sourceVertexId;
    targetVertexId_ = targetVertexId;
    mode_ = mode;
    stepIndex_ = 0;
}

ValidationResult Validator::validateTraversal(const Graph& graph,
                                              const int* order,
                                              int count,
                                              int startVertex) const {
    const int n = graph.getVertexCount();
    if (n == 0) return {count == 0, count == 0 ? "Empty traversal valid" : "Non-empty traversal on empty graph"};
    if (!order || count <= 0 || startVertex < 0 || startVertex >= n) {
        return {false, "Invalid traversal parameters"};
    }
    if (order[0] != startVertex) {
        return {false, "Traversal must start at startVertex"};
    }

    bool* seen = new bool[n];
    for (int i = 0; i < n; ++i) seen[i] = false;
    for (int i = 0; i < count; ++i) {
        int v = order[i];
        if (v < 0 || v >= n || seen[v]) {
            delete[] seen;
            return {false, "Traversal contains invalid or duplicate vertex"};
        }
        seen[v] = true;
    }
    delete[] seen;
    return {true, "Traversal visits each reachable vertex at most once"};
}

ValidationResult Validator::validateShortestPath(const Graph& graph,
                                                 const int* path,
                                                 int pathLen,
                                                 double reportedDist,
                                                 int source,
                                                 int target) const {
    const int n = graph.getVertexCount();
    if (!path || pathLen <= 0 || source < 0 || source >= n || target < 0 || target >= n) {
        return {false, "Invalid shortest path"};
    }
    if (path[0] != source || path[pathLen - 1] != target) {
        return {false, "Path endpoints do not match source/target"};
    }

    double sum = 0.0;
    const int eCount = graph.getEdgeCount();
    for (int i = 0; i + 1 < pathLen; ++i) {
        int u = path[i];
        int v = path[i + 1];
        bool found = false;
        double bestW = 0.0;
        for (int eIdx = 0; eIdx < eCount; ++eIdx) {
            const Edge* e = graph.getEdge(eIdx);
            if (!e) continue;
            bool matches = (e->from == u && e->to == v) || (!e->directed && e->from == v && e->to == u);
            if (matches && (!found || e->weight < bestW)) {
                found = true;
                bestW = e->weight;
            }
        }
        if (!found) {
            return {false, "Path uses non-existent edge"};
        }
        sum += bestW;
    }

    if (std::abs(sum - reportedDist) > 1e-6) {
        return {false, "Path weight does not match reported distance"};
    }
    return {true, "Shortest path edges and total weight verified"};
}

ValidationResult Validator::validateMST(const Graph& graph,
                                        const int* edgeIds,
                                        int edgeCount,
                                        double expectedTotalWeight) const {
    const int n = graph.getVertexCount();
    if (n == 0) return {edgeCount == 0, "Empty graph"};
    if (!graph.isConnected()) {
        return {false, "Graph is disconnected; spanning tree does not exist"};
    }
    if (!edgeIds || edgeCount != n - 1) {
        return {false, "MST must contain exactly V - 1 edges"};
    }

    const int totalEdges = graph.getEdgeCount();
    bool* usedEdge = new bool[totalEdges];
    for (int i = 0; i < totalEdges; ++i) usedEdge[i] = false;

    UnionFind uf(n);
    double totalW = 0.0;
    for (int i = 0; i < edgeCount; ++i) {
        int eid = edgeIds[i];
        if (eid < 0 || eid >= totalEdges || usedEdge[eid]) {
            delete[] usedEdge;
            return {false, "Duplicate or invalid edge id in MST"};
        }
        usedEdge[eid] = true;
        const Edge* e = graph.getEdge(eid);
        if (!e || !uf.unite(e->from, e->to)) {
            delete[] usedEdge;
            return {false, "Selected edges contain a cycle"};
        }
        totalW += e->weight;
    }
    delete[] usedEdge;

    if (uf.getComponentCount() != 1) {
        return {false, "Selected edges do not connect all vertices"};
    }
    if (std::abs(totalW - expectedTotalWeight) > 1e-6) {
        return {false, "MST total weight does not match optimal weight"};
    }
    return {true, "MST verified: V-1 edges, connected, acyclic, optimal weight"};
}

ValidationResult Validator::validateTopologicalOrder(const Graph& graph,
                                                     const int* order,
                                                     int count) const {
    const int n = graph.getVertexCount();
    if (n == 0) return {count == 0, "Empty graph"};
    if (!order || count != n) {
        return {false, "Topological order must include all V vertices"};
    }

    int* pos = new int[n];
    for (int i = 0; i < n; ++i) pos[i] = -1;
    for (int i = 0; i < count; ++i) {
        int v = order[i];
        if (v < 0 || v >= n || pos[v] != -1) {
            delete[] pos;
            return {false, "Topological order has invalid or duplicate vertex"};
        }
        pos[v] = i;
    }

    const int eCount = graph.getEdgeCount();
    for (int i = 0; i < eCount; ++i) {
        const Edge* e = graph.getEdge(i);
        if (!e) continue;
        if (!e->directed) {
            delete[] pos;
            return {false, "Undirected edge violates DAG assumption"};
        }
        if (pos[e->from] >= pos[e->to]) {
            delete[] pos;
            return {false, "Directed edge (u, v) appears out of topological order"};
        }
    }

    delete[] pos;
    return {true, "Topological order verified for all directed edges"};
}

ValidationResult Validator::validateBipartite(const Graph& graph,
                                              const int* colors,
                                              int count) const {
    const int n = graph.getVertexCount();
    if (n == 0) return {count == 0, "Empty graph"};
    if (!colors || count != n) {
        return {false, "Colour assignment must cover all V vertices"};
    }
    for (int i = 0; i < n; ++i) {
        if (colors[i] != 0 && colors[i] != 1) {
            return {false, "Vertex colour must be 0 or 1"};
        }
    }
    const int eCount = graph.getEdgeCount();
    for (int i = 0; i < eCount; ++i) {
        const Edge* e = graph.getEdge(i);
        if (!e) continue;
        if (colors[e->from] == colors[e->to]) {
            return {false, "Edge connects two vertices of the same colour"};
        }
    }
    return {true, "Bipartite 2-colouring verified: no monochromatic edges"};
}

void Validator::reset() {
    activeLevelId_ = 0;
    sourceVertexId_ = -1;
    targetVertexId_ = -1;
    mode_ = MODE_BFS;
    stepIndex_ = 0;
}

ValidationResult Validator::validateStep(const Graph& graph, int id) const {
    if (activeLevelId_ == 0) {
        return ValidationResult{false, "No active level configured for validation"};
    }

    // -------------------------------------------------------------------------
    // Level 1.1: Map the City (vertex inspection; no heat-capacity formula)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == 11) {
        if (!graph.hasVertex(id)) {
            return ValidationResult{false, "Invalid vertex ID for Level 1.1"};
        }
        const DegreeInfo info = Level1_1::getDegreeInfo(graph, id);
        return ValidationResult{
            true,
            "Inspected vertex " + std::to_string(info.vertexId) +
                " (degree " + std::to_string(info.degree) + ")"
        };
    }

    // -------------------------------------------------------------------------
    // Level 1.2: Scout the Districts (BFS/DFS step; no heat-capacity formula)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level1_2::LEVEL_ID) {
        const int start = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level1_2::DEFAULT_START_VERTEX;
        std::vector<TraversalStep> steps;
        const std::vector<int> expected = (mode_ == MODE_DFS)
            ? Level1_2::runDfs(graph, start, steps)
            : Level1_2::runBfs(graph, start, steps);

        if (expected.empty()) {
            return ValidationResult{false, "Invalid start vertex for Level 1.2 traversal"};
        }
        if (stepIndex_ < 0 || stepIndex_ >= static_cast<int>(expected.size())) {
            return ValidationResult{false, "Traversal already complete"};
        }
        if (expected[stepIndex_] != id) {
            return ValidationResult{
                false,
                "Incorrect vertex " + std::to_string(id) + " at traversal step " +
                    std::to_string(stepIndex_)
            };
        }
        ++stepIndex_;
        return ValidationResult{
            true,
            "Valid traversal step " + std::to_string(stepIndex_) + "/" +
                std::to_string(expected.size())
        };
    }

    // -------------------------------------------------------------------------
    // Level 2.1: Fastest Escape (Dijkstra route; wires heat-capacity formula)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level2_1::LEVEL_ID) {
        const int src = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level2_1::DEFAULT_SOURCE_VERTEX;
        const int dst = (targetVertexId_ >= 0) ? targetVertexId_ : Level2_1::DEFAULT_TARGET_VERTEX;
        const EscapeRouteReport report = Level2_1::computeFastestEscape(graph, src, dst);
        if (report.rejectedNegativeWeight) {
            return ValidationResult{false, "Dijkstra rejected negative-weight edge"};
        }
        if (!report.reachable || report.path.empty()) {
            return ValidationResult{false, "Target is unreachable from source"};
        }
        const int heatCap = ScoreManager::computeRouteHeatCapacity(report.shortestDistance);
        if (stepIndex_ < 0 || stepIndex_ >= static_cast<int>(report.path.size())) {
            return ValidationResult{false, "Route already complete", heatCap};
        }
        if (report.path[stepIndex_] != id) {
            return ValidationResult{
                false,
                "Vertex " + std::to_string(id) + " is not the next optimal route step",
                heatCap
            };
        }
        ++stepIndex_;
        return ValidationResult{
            true,
            "Valid escape route step " + std::to_string(stepIndex_) + "/" +
                std::to_string(report.path.size()),
            heatCap
        };
    }

    // -------------------------------------------------------------------------
    // Level 2.2: Toll Trap (Bellman-Ford route; wires heat-capacity formula)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level2_2::LEVEL_ID) {
        const int src = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level2_2::DEFAULT_SOURCE_VERTEX;
        const int dst = (targetVertexId_ >= 0) ? targetVertexId_ : Level2_2::DEFAULT_TARGET_VERTEX;
        const TollRouteReport report = Level2_2::computeTollRoute(graph, src, dst);
        if (report.hasNegativeCycleReachableFromSource) {
            return ValidationResult{false, "Reachable negative cycle detected"};
        }
        if (!report.reachable || report.path.empty()) {
            return ValidationResult{false, "Target is unreachable from source"};
        }
        const int heatCap = ScoreManager::computeRouteHeatCapacity(report.shortestDistance);
        if (stepIndex_ < 0 || stepIndex_ >= static_cast<int>(report.path.size())) {
            return ValidationResult{false, "Toll route already complete", heatCap};
        }
        if (report.path[stepIndex_] != id) {
            return ValidationResult{
                false,
                "Vertex " + std::to_string(id) + " is not the next optimal toll route step",
                heatCap
            };
        }
        ++stepIndex_;
        return ValidationResult{
            true,
            "Valid toll route step " + std::to_string(stepIndex_) + "/" +
                std::to_string(report.path.size()),
            heatCap
        };
    }

    // -------------------------------------------------------------------------
    // Level 3.1: Build the Tunnel (Kruskal MST edge step; no heat-capacity formula)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level3_1::LEVEL_ID) {
        const TunnelPlanReport report = Level3_1::computeTunnelPlan(graph);
        if (report.graphDisconnected) {
            return ValidationResult{false, "Graph is disconnected; no spanning tree exists"};
        }
        if (stepIndex_ < 0 || stepIndex_ >= static_cast<int>(report.mstEdges.size())) {
            return ValidationResult{false, "MST construction already complete"};
        }
        if (report.mstEdges[stepIndex_].id != id) {
            return ValidationResult{
                false,
                "Edge " + std::to_string(id) + " is not the next Kruskal MST edge"
            };
        }
        ++stepIndex_;
        return ValidationResult{
            true,
            "Valid MST edge " + std::to_string(stepIndex_) + "/" +
                std::to_string(report.mstEdges.size())
        };
    }

    // -------------------------------------------------------------------------
    // Level 3.2: Power the District (Prim MST edge step)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level3_2::LEVEL_ID) {
        const int start = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level3_2::DEFAULT_START_VERTEX;
        const PowerGridReport report = Level3_2::computePowerGrid(graph, start);
        if (report.graphDisconnected) {
            return ValidationResult{false, "Graph is disconnected; no spanning tree exists"};
        }
        if (stepIndex_ < 0 || stepIndex_ >= static_cast<int>(report.mstEdges.size())) {
            return ValidationResult{false, "Prim MST construction already complete"};
        }
        if (report.mstEdges[stepIndex_].id != id) {
            return ValidationResult{
                false,
                "Edge " + std::to_string(id) + " is not the next Prim MST edge"
            };
        }
        ++stepIndex_;
        return ValidationResult{
            true,
            "Valid Prim MST edge " + std::to_string(stepIndex_) + "/" +
                std::to_string(report.mstEdges.size())
        };
    }

    // -------------------------------------------------------------------------
    // Level 4.1: Schedule the Heist (Kahn's topological sort step)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level4_1::LEVEL_ID) {
        const HeistScheduleReport report = Level4_1::computeSchedule(graph);
        if (report.hasCycle) {
            return ValidationResult{false, "Directed cycle detected; topological order impossible"};
        }
        if (stepIndex_ < 0 || stepIndex_ >= static_cast<int>(report.order.size())) {
            return ValidationResult{false, "Topological schedule already complete"};
        }
        if (report.order[stepIndex_] != id) {
            return ValidationResult{
                false,
                "Vertex " + std::to_string(id) + " is not the next Kahn schedule vertex"
            };
        }
        ++stepIndex_;
        return ValidationResult{
            true,
            "Valid schedule step " + std::to_string(stepIndex_) + "/" +
                std::to_string(report.order.size())
        };
    }

    // -------------------------------------------------------------------------
    // Level 4.2: Crew Assignment (Bipartite BFS 2-coloring step)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level4_2::LEVEL_ID) {
        if (!graph.hasVertex(id)) {
            return ValidationResult{false, "Invalid vertex ID for Level 4.2"};
        }
        const CrewAssignmentReport report = Level4_2::checkCrewAssignment(graph);
        if (!report.isBipartite) {
            return ValidationResult{false, "Graph is not bipartite (odd-cycle conflict detected)"};
        }
        ++stepIndex_;
        const int grp = (id < static_cast<int>(report.color.size())) ? report.color[id] : -1;
        return ValidationResult{
            true,
            "Vertex " + std::to_string(id) + " assigned to Team " + (grp == 0 ? "A" : "B")
        };
    }

    // -------------------------------------------------------------------------
    // Level 5.1: Find the Weak Point (Bridge edge or Articulation vertex step)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level5_1::LEVEL_ID) {
        const WeakPointReport report = Level5_1::analyzeWeakPoints(graph);
        for (const Edge& b : report.bridges) {
            if (b.id == id) {
                ++stepIndex_;
                return ValidationResult{true, "Identified bridge edge " + std::to_string(id)};
            }
        }
        for (int ap : report.articulationPoints) {
            if (ap == id) {
                ++stepIndex_;
                return ValidationResult{true, "Identified articulation point " + std::to_string(id)};
            }
        }
        return ValidationResult{false, "ID " + std::to_string(id) + " is neither a bridge nor an articulation point"};
    }

    // -------------------------------------------------------------------------
    // Level 5.2: Escape Capacity (Edmonds-Karp max-flow vertex step)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level5_2::LEVEL_ID) {
        if (!graph.hasVertex(id)) {
            return ValidationResult{false, "Invalid vertex ID for Level 5.2"};
        }
        ++stepIndex_;
        return ValidationResult{true, "Augmenting-path vertex " + std::to_string(id) + " recorded"};
    }

    return ValidationResult{false, "Validation not implemented for level " + std::to_string(activeLevelId_)};
}

ValidationResult Validator::validateSubmission(const Graph& graph,
                                               const std::vector<int>& sequence) const {
    if (activeLevelId_ == 0) {
        return ValidationResult{false, "No active level configured for validation"};
    }

    // Note: ScoreManager::computeRouteHeatCapacity is wired ONLY into route
    // missions (Levels 2.1 and 2.2) below, and intentionally NOT touched for
    // Levels 1.1, 1.2, or 3.1.

    // -------------------------------------------------------------------------
    // Level 1.1: Map the City
    // -------------------------------------------------------------------------
    if (activeLevelId_ == 11) {
        if (sourceVertexId_ >= 0) {
            if (!graph.hasVertex(sourceVertexId_)) {
                return ValidationResult{false, "Invalid vertex ID for Level 1.1"};
            }
            const std::vector<int> expectedNeighbors = Level1_1::getNeighborList(graph, sourceVertexId_);
            if (sequence == expectedNeighbors) {
                return ValidationResult{true, "Neighbor list matches vertex adjacency"};
            }
            return ValidationResult{false, "Neighbor list does not match vertex adjacency"};
        }

        const GraphSummary summary = Level1_1::getSummary(graph);
        if (sequence.size() == 4 &&
            sequence[0] == summary.vertexCount &&
            sequence[1] == summary.edgeCount &&
            sequence[2] == (summary.connected ? 1 : 0) &&
            sequence[3] == (summary.hasCycle ? 1 : 0)) {
            return ValidationResult{true, "Graph summary matches city network"};
        }
        return ValidationResult{false, "Graph summary does not match city network"};
    }

    // -------------------------------------------------------------------------
    // Level 1.2: Scout the Districts
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level1_2::LEVEL_ID) {
        const int start = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level1_2::DEFAULT_START_VERTEX;
        const bool ok = (mode_ == MODE_DFS)
            ? Level1_2::verifyDfsOrder(graph, start, sequence)
            : Level1_2::verifyBfsOrder(graph, start, sequence);

        if (ok) {
            return ValidationResult{
                true,
                (mode_ == MODE_DFS) ? "Valid DFS traversal order" : "Valid BFS traversal order"
            };
        }
        return ValidationResult{
            false,
            (mode_ == MODE_DFS) ? "Invalid DFS traversal order" : "Invalid BFS traversal order"
        };
    }

    // -------------------------------------------------------------------------
    // Level 2.1: Fastest Escape (Dijkstra route + ScoreManager heat capacity)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level2_1::LEVEL_ID) {
        const int src = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level2_1::DEFAULT_SOURCE_VERTEX;
        const int dst = (targetVertexId_ >= 0) ? targetVertexId_ : Level2_1::DEFAULT_TARGET_VERTEX;
        const EscapeRouteReport report = Level2_1::computeFastestEscape(graph, src, dst);
        if (report.rejectedNegativeWeight) {
            return ValidationResult{false, "Dijkstra rejected negative-weight edge"};
        }
        if (!report.reachable) {
            return ValidationResult{false, "Target is unreachable from source"};
        }
        const int heatCap = ScoreManager::computeRouteHeatCapacity(report.shortestDistance);
        if (Level2_1::verifyPlayerPath(graph, src, dst, sequence)) {
            return ValidationResult{
                true,
                "Valid optimal escape route (heat capacity: " + std::to_string(heatCap) + ")",
                heatCap
            };
        }
        return ValidationResult{false, "Submitted path is not an optimal escape route", heatCap};
    }

    // -------------------------------------------------------------------------
    // Level 2.2: Toll Trap (Bellman-Ford route + ScoreManager heat capacity)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level2_2::LEVEL_ID) {
        const int src = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level2_2::DEFAULT_SOURCE_VERTEX;
        const int dst = (targetVertexId_ >= 0) ? targetVertexId_ : Level2_2::DEFAULT_TARGET_VERTEX;
        const TollRouteReport report = Level2_2::computeTollRoute(graph, src, dst);
        if (report.hasNegativeCycleReachableFromSource) {
            return ValidationResult{false, "Reachable negative cycle detected"};
        }
        if (!report.reachable) {
            return ValidationResult{false, "Target is unreachable from source"};
        }
        const int heatCap = ScoreManager::computeRouteHeatCapacity(report.shortestDistance);
        if (Level2_2::verifyPlayerPath(graph, src, dst, sequence)) {
            return ValidationResult{
                true,
                "Valid optimal toll route (heat capacity: " + std::to_string(heatCap) + ")",
                heatCap
            };
        }
        return ValidationResult{false, "Submitted path is not an optimal toll route", heatCap};
    }

    // -------------------------------------------------------------------------
    // Level 3.1: Build the Tunnel (Kruskal MST)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level3_1::LEVEL_ID) {
        if (Level3_1::verifyPlayerSelection(graph, sequence)) {
            return ValidationResult{true, "Valid minimum spanning tree selection"};
        }
        return ValidationResult{false, "Invalid minimum spanning tree selection"};
    }

    // -------------------------------------------------------------------------
    // Level 3.2: Power the District (Prim MST)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level3_2::LEVEL_ID) {
        if (Level3_2::verifyPlayerSelection(graph, sequence)) {
            return ValidationResult{true, "Valid Prim minimum spanning tree selection"};
        }
        return ValidationResult{false, "Invalid Prim minimum spanning tree selection"};
    }

    // -------------------------------------------------------------------------
    // Level 4.1: Schedule the Heist (Kahn Topological Sort)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level4_1::LEVEL_ID) {
        if (Level4_1::isValidTopologicalOrder(graph, sequence)) {
            return ValidationResult{true, "Valid topological ordering"};
        }
        return ValidationResult{false, "Invalid topological ordering or cycle present"};
    }

    // -------------------------------------------------------------------------
    // Level 4.2: Crew Assignment (Bipartite 2-Colouring)
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level4_2::LEVEL_ID) {
        if (Level4_2::verifyCrewSplit(graph, sequence)) {
            return ValidationResult{true, "Valid bipartite crew split"};
        }
        return ValidationResult{false, "Invalid crew split or graph is not bipartite"};
    }

    // -------------------------------------------------------------------------
    // Level 5.1: Find the Weak Point (Bridges + Articulation Points)
    // Sequence encoding: [bridgeCount, b_0..b_{k-1}, ap_0..ap_{m-1}]
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level5_1::LEVEL_ID) {
        if (sequence.empty() || sequence[0] < 0 ||
            1 + static_cast<std::size_t>(sequence[0]) > sequence.size()) {
            return ValidationResult{false, "Invalid weak-point submission format"};
        }
        const int bCount = sequence[0];
        std::vector<int> bridges(sequence.begin() + 1, sequence.begin() + 1 + bCount);
        std::vector<int> aps(sequence.begin() + 1 + bCount, sequence.end());
        return validateWeakPoints(graph, bridges, aps);
    }

    // -------------------------------------------------------------------------
    // Level 5.2: Escape Capacity (Edmonds-Karp Max Flow)
    // Sequence encoding: [maxFlowValue, optional cutEdgeIds...]
    // -------------------------------------------------------------------------
    if (activeLevelId_ == Level5_2::LEVEL_ID) {
        if (sequence.empty()) {
            return ValidationResult{false, "Empty max-flow submission"};
        }
        const double flowVal = static_cast<double>(sequence[0]);
        std::vector<int> cutIds(sequence.begin() + 1, sequence.end());
        return validateMaxFlow(graph, flowVal, cutIds);
    }

    return ValidationResult{false, "Validation not implemented for level " + std::to_string(activeLevelId_)};
}

ValidationResult Validator::validateComponentCount(const Graph& graph, int answer) const {
    if (Level1_2::verifyComponentCount(graph, answer)) {
        return ValidationResult{true, "Correct connected component count"};
    }
    return ValidationResult{false, "Incorrect connected component count"};
}

ValidationResult Validator::validateCycleAnswer(const Graph& graph, bool answer) const {
    if (Level1_2::verifyCycleAnswer(graph, answer)) {
        return ValidationResult{true, "Correct cycle detection answer"};
    }
    return ValidationResult{false, "Incorrect cycle detection answer"};
}

ValidationResult Validator::validateWeakPoints(const Graph& graph,
                                               const std::vector<int>& bridgeEdgeIds,
                                               const std::vector<int>& articulationVertexIds) const {
    if (Level5_1::verifyWeakPoints(graph, bridgeEdgeIds, articulationVertexIds)) {
        return ValidationResult{true, "Exact bridge and articulation point sets verified"};
    }
    return ValidationResult{false, "Bridge or articulation point set mismatch"};
}

ValidationResult Validator::validateMaxFlow(const Graph& graph,
                                            double playerMaxFlow,
                                            const std::vector<int>& playerCutEdgeIds) const {
    const int src = (sourceVertexId_ >= 0) ? sourceVertexId_ : Level5_2::DEFAULT_SOURCE_VERTEX;
    const int dst = (targetVertexId_ >= 0) ? targetVertexId_ : Level5_2::DEFAULT_TARGET_VERTEX;
    if (Level5_2::verifyEscapeCapacity(graph, src, dst, playerMaxFlow, playerCutEdgeIds)) {
        return ValidationResult{true, "Valid maximum flow and min-cut verified"};
    }
    return ValidationResult{false, "Max-flow or min-cut verification failed"};
}

} // namespace EscapeNetwork

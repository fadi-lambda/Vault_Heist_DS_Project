#include "Level5_2.h"
#include <cmath>
#include <queue>
#include <vector>

namespace EscapeNetwork {

bool Level5_2::loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err) {
    LevelManager manager;
    return manager.loadLevelById(LEVEL_ID, outGraph, outMeta, err);
}

EscapeCapacityReport Level5_2::computeEscapeCapacity(const Graph& graph,
                                                     int sourceVertexId,
                                                     int sinkVertexId) {
    EscapeCapacityReport report;
    MaxFlowResult res = edmondsKarp(graph, sourceVertexId, sinkVertexId);
    report.maxFlowValue = res.maxFlowValue;
    report.minCutEdges = res.minCutEdges;
    return report;
}

bool Level5_2::verifyEscapeCapacity(const Graph& graph,
                                    int sourceVertexId,
                                    int sinkVertexId,
                                    double playerMaxFlow,
                                    const std::vector<int>& playerCutEdgeIds) {
    const MaxFlowResult res = edmondsKarp(graph, sourceVertexId, sinkVertexId);
    if (std::abs(playerMaxFlow - res.maxFlowValue) > 1e-6) {
        return false;
    }

    if (playerCutEdgeIds.empty()) {
        return true;
    }

    const int n = graph.getVertexCount();
    const int eCount = graph.getEdgeCount();
    std::vector<bool> cutMask(eCount, false);
    double cutSum = 0.0;
    for (int eid : playerCutEdgeIds) {
        if (eid < 0 || eid >= eCount || cutMask[eid]) {
            return false;
        }
        cutMask[eid] = true;
        const Edge* e = graph.getEdge(eid);
        if (!e) return false;
        cutSum += e->capacity;
    }

    if (std::abs(cutSum - res.maxFlowValue) > 1e-6) {
        return false;
    }

    // Verify removing cut edges disconnects source from sink in directed graph
    if (sourceVertexId < 0 || sourceVertexId >= n || sinkVertexId < 0 || sinkVertexId >= n) {
        return false;
    }
    std::vector<bool> visited(n, false);
    std::queue<int> q;
    visited[sourceVertexId] = true;
    q.push(sourceVertexId);
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        for (const AdjEntry& adj : graph.getNeighbors(u)) {
            if (cutMask[adj.edgeId]) continue;
            if (!visited[adj.to]) {
                visited[adj.to] = true;
                q.push(adj.to);
            }
        }
    }
    return !visited[sinkVertexId];
}

} // namespace EscapeNetwork

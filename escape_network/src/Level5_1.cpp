#include "Level5_1.h"

namespace EscapeNetwork {

namespace {

void sortInts(std::vector<int>& arr) {
    for (size_t i = 1; i < arr.size(); ++i) {
        int key = arr[i];
        size_t j = i;
        while (j > 0 && arr[j - 1] > key) {
            arr[j] = arr[j - 1];
            --j;
        }
        arr[j] = key;
    }
}

} // namespace

bool Level5_1::loadPredefinedGraph(Graph& outGraph, LevelMetadata& outMeta, std::string& err) {
    LevelManager manager;
    return manager.loadLevelById(LEVEL_ID, outGraph, outMeta, err);
}

WeakPointReport Level5_1::analyzeWeakPoints(const Graph& graph) {
    WeakPointReport report;
    const BridgeArticulationResult result = findBridgesAndArticulationPoints(graph);
    report.bridges = result.bridges;
    report.articulationPoints = result.articulationPoints;
    return report;
}

bool Level5_1::verifyWeakPoints(const Graph& graph,
                                const std::vector<int>& bridgeEdgeIds,
                                const std::vector<int>& articulationVertexIds) {
    const WeakPointReport truth = analyzeWeakPoints(graph);

    if (bridgeEdgeIds.size() != truth.bridges.size() ||
        articulationVertexIds.size() != truth.articulationPoints.size()) {
        return false;
    }

    std::vector<int> expectedBridges;
    expectedBridges.reserve(truth.bridges.size());
    for (const Edge& e : truth.bridges) {
        expectedBridges.push_back(e.id);
    }
    sortInts(expectedBridges);

    std::vector<int> actualBridges = bridgeEdgeIds;
    sortInts(actualBridges);
    for (size_t i = 0; i < actualBridges.size(); ++i) {
        if (!graph.getEdge(actualBridges[i])) {
            return false;
        }
        if (i > 0 && actualBridges[i] == actualBridges[i - 1]) {
            return false;
        }
    }
    if (actualBridges != expectedBridges) {
        return false;
    }

    std::vector<int> expectedAps = truth.articulationPoints;
    sortInts(expectedAps);

    std::vector<int> actualAps = articulationVertexIds;
    sortInts(actualAps);
    for (size_t i = 0; i < actualAps.size(); ++i) {
        if (!graph.hasVertex(actualAps[i])) {
            return false;
        }
        if (i > 0 && actualAps[i] == actualAps[i - 1]) {
            return false;
        }
    }
    return actualAps == expectedAps;
}

} // namespace EscapeNetwork

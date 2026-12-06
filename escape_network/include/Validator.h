#pragma once

#include <string>
#include <vector>

namespace EscapeNetwork {

class Graph;

struct ValidationResult {
    bool valid = false;
    std::string message;
    // Populated ONLY for route missions (Levels 2.1 and 2.2) via
    // ScoreManager::computeRouteHeatCapacity; remains 0 for 1.1, 1.2, and 3.1.
    int heatCapacity = 0;
};

// Structurally separate from Graph/algorithm implementations and any GUI code.
// Independently re-derives ground truth via Level1_1..Level5_2 verifiers.
class Validator {
public:
    static const int MODE_BFS = 0;
    static const int MODE_DFS = 1;

    Validator() = default;

    // Configure which mission (11..52) and endpoints are active.
    // Passing -1 for sourceVertexId / targetVertexId uses the level's defaults
    // (for Level 1.1, sourceVertexId == -1 validates the GraphSummary tuple).
    void configure(int levelId,
                   int sourceVertexId = -1,
                   int targetVertexId = -1,
                   int mode = MODE_BFS);

    ValidationResult validateStep(const Graph& graph, int id) const;
    ValidationResult validateSubmission(const Graph& graph,
                                        const std::vector<int>& sequence) const;

    // §7.1 Independent Correctness Validators (no std::vector, no enum, no globals)
    ValidationResult validateTraversal(const Graph& graph,
                                       const int* order,
                                       int count,
                                       int startVertex) const;

    ValidationResult validateShortestPath(const Graph& graph,
                                          const int* path,
                                          int pathLen,
                                          double reportedDist,
                                          int source,
                                          int target) const;

    ValidationResult validateMST(const Graph& graph,
                                 const int* edgeIds,
                                 int edgeCount,
                                 double expectedTotalWeight) const;

    ValidationResult validateTopologicalOrder(const Graph& graph,
                                              const int* order,
                                              int count) const;

    ValidationResult validateBipartite(const Graph& graph,
                                       const int* colors,
                                       int count) const;

    // Level 1.2 auxiliary checks (delegate to Level1_2 verifiers).
    ValidationResult validateComponentCount(const Graph& graph, int answer) const;
    ValidationResult validateCycleAnswer(const Graph& graph, bool answer) const;

    // Level 5.1 auxiliary check (delegates to Level5_1::verifyWeakPoints).
    ValidationResult validateWeakPoints(const Graph& graph,
                                        const std::vector<int>& bridgeEdgeIds,
                                        const std::vector<int>& articulationVertexIds) const;

    // Level 5.2 auxiliary check (delegates to Level5_2::verifyEscapeCapacity).
    ValidationResult validateMaxFlow(const Graph& graph,
                                     double playerMaxFlow,
                                     const std::vector<int>& playerCutEdgeIds = {}) const;

    void reset();

    int getActiveLevelId() const { return activeLevelId_; }
    int getStepIndex() const { return stepIndex_; }

private:
    int activeLevelId_ = 0;
    int sourceVertexId_ = -1;
    int targetVertexId_ = -1;
    int mode_ = MODE_BFS;
    mutable int stepIndex_ = 0;
};

} // namespace EscapeNetwork

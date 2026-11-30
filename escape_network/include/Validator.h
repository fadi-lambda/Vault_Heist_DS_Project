#pragma once

#include <string>
#include <vector>

namespace EscapeNetwork {

class Graph;

struct ValidationResult {
    bool valid = false;
    std::string message;
};

// Structurally separate from Graph/algorithm implementations and any GUI code.
// Independent §7.1 validation checks (MST, Topo, Bipartite, Path, Traversal).
class Validator {
public:
    Validator() = default;

    ValidationResult validateStep(const Graph& graph, int vertexId) const;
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

    void reset();
};

} // namespace EscapeNetwork

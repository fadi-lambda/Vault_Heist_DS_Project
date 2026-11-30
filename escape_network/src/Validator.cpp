#include "Validator.h"
#include "Graph.h"
#include "UnionFind.h"
#include <cmath>

namespace EscapeNetwork {

ValidationResult Validator::validateStep(const Graph& /*graph*/, int /*vertexId*/) const {
    return ValidationResult{false, "Validation not yet implemented"};
}

ValidationResult Validator::validateSubmission(const Graph& /*graph*/,
                                               const std::vector<int>& /*sequence*/) const {
    return ValidationResult{false, "Validation not yet implemented"};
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
}

} // namespace EscapeNetwork

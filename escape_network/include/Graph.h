#pragma once

#include <string>
#include "Containers.h"

namespace EscapeNetwork {

struct Vertex {
    int id;
    std::string label;
    float x;
    float y;
};

struct Edge {
    int id;
    int from;
    int to;
    double weight;
    double capacity;
    bool directed;
};

struct AdjEntry {
    int to;
    int edgeId;
};

class Graph {
public:
    Graph() = default;

    int addVertex(const std::string& label, float x, float y);
    int addEdge(int from, int to, double weight, double capacity = 0.0, bool directed = false);

    const DynArray<AdjEntry>& getNeighbors(int vertexId) const;
    int getVertexCount() const;
    int getEdgeCount() const;

    bool hasVertex(int vertexId) const;
    const Vertex* getVertex(int vertexId) const;
    const Edge* getEdge(int edgeId) const;
    const DynArray<Vertex>& getVertices() const;
    const DynArray<Edge>& getEdges() const;

    bool isConnected() const;
    DynArray<DynArray<int>> getConnectedComponents() const;
    bool hasCycle() const;

private:
    DynArray<Vertex> vertices;
    DynArray<Edge> edges;
    DynArray<DynArray<AdjEntry>> adj;
    int nextVertexId = 0;
    int nextEdgeId = 0;
};

} // namespace EscapeNetwork

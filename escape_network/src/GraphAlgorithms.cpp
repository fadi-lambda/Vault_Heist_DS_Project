#include "GraphAlgorithms.h"
#include "UnionFind.h"

#include <limits>
#include <utility>

namespace EscapeNetwork {

namespace {

template <typename Compare>
void mergeSortEdgesRange(DynArray<Edge>& arr, DynArray<Edge>& buf,
                         size_t left, size_t right, Compare comp) {
    if (right - left <= 1) {
        return;
    }
    const size_t mid = left + (right - left) / 2;
    mergeSortEdgesRange(arr, buf, left, mid, comp);
    mergeSortEdgesRange(arr, buf, mid, right, comp);
    size_t i = left;
    size_t j = mid;
    size_t k = left;
    while (i < mid && j < right) {
        if (comp(arr[j], arr[i])) {
            buf[k++] = arr[j++];
        } else {
            buf[k++] = arr[i++];
        }
    }
    while (i < mid) {
        buf[k++] = arr[i++];
    }
    while (j < right) {
        buf[k++] = arr[j++];
    }
    for (size_t idx = left; idx < right; ++idx) {
        arr[idx] = buf[idx];
    }
}

template <typename Compare>
void mergeSortEdges(DynArray<Edge>& arr, Compare comp) {
    if (arr.size() <= 1) {
        return;
    }
    DynArray<Edge> buf(arr.size());
    mergeSortEdgesRange(arr, buf, 0, arr.size(), comp);
}

std::string vertexName(const Graph& graph, int vertexId) {
    const Vertex* v = graph.getVertex(vertexId);
    if (!v) {
        return std::to_string(vertexId);
    }
    return v->label + " (" + std::to_string(vertexId) + ")";
}

std::string joinIds(const DynArray<int>& ids) {
    std::string out;
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) {
            out += ", ";
        }
        out += std::to_string(ids[i]);
    }
    return out;
}

DynArray<int> bfsImpl(const Graph& graph, int startVertexId, DynArray<TraversalStep>* steps) {
    DynArray<int> order;
    if (steps) {
        steps->clear();
    }
    if (!graph.hasVertex(startVertexId)) {
        return order;
    }

    DynArray<bool> discovered(graph.getVertexCount(), false);
    Queue<int> queue;
    discovered[startVertexId] = true;
    queue.push(startVertexId);

    if (steps) {
        TraversalStep init;
        init.frontierVertexIds.push_back(startVertexId);
        init.label = "BFS start: enqueue " + vertexName(graph, startVertexId);
        steps->push_back(init);
    }

    while (!queue.empty()) {
        const int u = queue.front();
        queue.pop();
        order.push_back(u);

        DynArray<int> enqueued;
        for (const AdjEntry& entry : graph.getNeighbors(u)) {
            if (!discovered[entry.to]) {
                discovered[entry.to] = true;
                queue.push(entry.to);
                enqueued.push_back(entry.to);
            }
        }

        if (steps) {
            TraversalStep step;
            step.currentVertexId = u;
            step.frontierVertexIds.reserve(queue.size());
            for (size_t qi = 0; qi < queue.size(); ++qi) {
                step.frontierVertexIds.push_back(queue.at(qi));
            }
            step.visitedVertexIds = order;
            step.label = "Dequeue " + vertexName(graph, u);
            step.label += enqueued.empty() ? "; no new neighbors" : "; enqueue " + joinIds(enqueued);
            steps->push_back(step);
        }
    }
    return order;
}

DynArray<int> dfsImpl(const Graph& graph, int startVertexId, DynArray<TraversalStep>* steps) {
    DynArray<int> order;
    if (steps) {
        steps->clear();
    }
    if (!graph.hasVertex(startVertexId)) {
        return order;
    }

    const int n = graph.getVertexCount();
    DynArray<bool> visited(n, false);
    DynArray<int> stack; // back() is top
    stack.push_back(startVertexId);

    // Frontier snapshot: unvisited stack entries, top first, without duplicates.
    auto snapshotFrontier = [&]() {
        DynArray<int> frontier;
        DynArray<bool> seen(n, false);
        for (int i = static_cast<int>(stack.size()) - 1; i >= 0; --i) {
            const int v = stack[i];
            if (!visited[v] && !seen[v]) {
                seen[v] = true;
                frontier.push_back(v);
            }
        }
        return frontier;
    };

    if (steps) {
        TraversalStep init;
        init.frontierVertexIds = snapshotFrontier();
        init.label = "DFS start: push " + vertexName(graph, startVertexId);
        steps->push_back(init);
    }

    while (!stack.empty()) {
        const int u = stack.back();
        stack.pop_back();
        if (visited[u]) {
            continue;
        }
        visited[u] = true;
        order.push_back(u);

        // Push neighbors in reverse so the first adjacency entry is explored
        // first (same order as the recursive formulation).
        const DynArray<AdjEntry>& nbrs = graph.getNeighbors(u);
        DynArray<int> pushed;
        for (int i = static_cast<int>(nbrs.size()) - 1; i >= 0; --i) {
            if (!visited[nbrs[i].to]) {
                stack.push_back(nbrs[i].to);
                pushed.insert(pushed.begin(), nbrs[i].to);
            }
        }

        if (steps) {
            TraversalStep step;
            step.currentVertexId = u;
            step.frontierVertexIds = snapshotFrontier();
            step.visitedVertexIds = order;
            step.label = "Visit " + vertexName(graph, u);
            step.label += pushed.empty() ? "; dead end, backtrack" : "; push " + joinIds(pushed);
            steps->push_back(step);
        }
    }
    return order;
}

} // namespace

DynArray<int> bfsOrder(const Graph& graph, int startVertexId) {
    return bfsImpl(graph, startVertexId, nullptr);
}

DynArray<int> dfsOrder(const Graph& graph, int startVertexId) {
    return dfsImpl(graph, startVertexId, nullptr);
}

DynArray<int> bfsOrder(const Graph& graph, int startVertexId, DynArray<TraversalStep>& outSteps) {
    return bfsImpl(graph, startVertexId, &outSteps);
}

DynArray<int> dfsOrder(const Graph& graph, int startVertexId, DynArray<TraversalStep>& outSteps) {
    return dfsImpl(graph, startVertexId, &outSteps);
}

DijkstraResult dijkstra(const Graph& graph, int sourceVertexId) {
    DijkstraResult result;

    // Reject negative weights up front -- never run partially.
    for (const Edge& e : graph.getEdges()) {
        if (e.weight < 0.0) {
            result.rejectedNegativeWeight = true;
            return result;
        }
    }

    const int n = graph.getVertexCount();
    const double INF = std::numeric_limits<double>::infinity();
    result.dist.assign(n, INF);
    result.prev.assign(n, -1);
    if (!graph.hasVertex(sourceVertexId)) {
        return result;
    }

    using HeapItem = std::pair<double, int>; // (distance, vertex)
    MinHeap<HeapItem> heap;
    DynArray<bool> settled(n, false);

    result.dist[sourceVertexId] = 0.0;
    heap.push(HeapItem(0.0, sourceVertexId));

    while (!heap.empty()) {
        const HeapItem top = heap.top();
        heap.pop();
        const int u = top.second;
        if (settled[u]) {
            continue; // stale entry (lazy deletion)
        }
        settled[u] = true;

        for (const AdjEntry& entry : graph.getNeighbors(u)) {
            const Edge* edge = graph.getEdge(entry.edgeId);
            if (!edge || settled[entry.to]) {
                continue;
            }
            const double candidate = result.dist[u] + edge->weight;
            if (candidate < result.dist[entry.to]) {
                result.dist[entry.to] = candidate;
                result.prev[entry.to] = u;
                heap.push(HeapItem(candidate, entry.to));
            }
        }
    }
    return result;
}

DynArray<int> extractPath(const DijkstraResult& result, int targetVertexId) {
    DynArray<int> path;
    if (result.rejectedNegativeWeight || targetVertexId < 0 ||
        targetVertexId >= static_cast<int>(result.dist.size()) ||
        result.dist[targetVertexId] == std::numeric_limits<double>::infinity()) {
        return path;
    }
    for (int v = targetVertexId; v != -1; v = result.prev[v]) {
        path.insert(path.begin(), v);
    }
    return path;
}

BellmanFordResult bellmanFord(const Graph& graph, int sourceVertexId) {
    BellmanFordResult result;
    const int n = graph.getVertexCount();
    const double INF = std::numeric_limits<double>::infinity();
    result.dist.assign(n, INF);
    result.prev.assign(n, -1);
    if (!graph.hasVertex(sourceVertexId)) {
        return result;
    }
    result.dist[sourceVertexId] = 0.0;

    // One pass over every adjacency entry (undirected edges appear in both
    // directions). Only relaxes FROM vertices already reached from the source.
    auto relaxAll = [&](bool apply) {
        bool improved = false;
        for (int u = 0; u < n; ++u) {
            if (result.dist[u] == INF) {
                continue; // not (yet) reachable from source -- skip
            }
            for (const AdjEntry& entry : graph.getNeighbors(u)) {
                const Edge* edge = graph.getEdge(entry.edgeId);
                if (!edge) {
                    continue;
                }
                const double candidate = result.dist[u] + edge->weight;
                if (candidate < result.dist[entry.to]) {
                    improved = true;
                    if (!apply) {
                        return true;
                    }
                    result.dist[entry.to] = candidate;
                    result.prev[entry.to] = u;
                }
            }
        }
        return improved;
    };

    for (int pass = 0; pass < n - 1; ++pass) {
        if (!relaxAll(true)) {
            break; // converged early
        }
    }

    // Extra (V-th) pass: any further improvement means a negative cycle that
    // is reachable from the source.
    result.hasNegativeCycleReachableFromSource = relaxAll(false);
    return result;
}

DynArray<int> extractPath(const BellmanFordResult& result, int targetVertexId) {
    DynArray<int> path;
    if (result.hasNegativeCycleReachableFromSource || targetVertexId < 0 ||
        targetVertexId >= static_cast<int>(result.dist.size()) ||
        result.dist[targetVertexId] == std::numeric_limits<double>::infinity()) {
        return path;
    }
    const int n = static_cast<int>(result.prev.size());
    for (int v = targetVertexId; v != -1; v = result.prev[v]) {
        path.insert(path.begin(), v);
        if (static_cast<int>(path.size()) > n) {
            return DynArray<int>(); // defensive: malformed prev chain
        }
    }
    return path;
}

PrimResult prim(const Graph& graph, int startVertexId) {
    PrimResult result;
    const int n = graph.getVertexCount();
    if (n == 0) {
        return result;
    }

    // Undirected view of every edge (MST ignores direction).
    DynArray<DynArray<AdjEntry>> undirectedAdj(n);
    for (const Edge& e : graph.getEdges()) {
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to) || e.from == e.to) {
            continue; // self-loops never belong to an MST
        }
        undirectedAdj[e.from].push_back(AdjEntry{e.to, e.id});
        undirectedAdj[e.to].push_back(AdjEntry{e.from, e.id});
    }

    // Heap item: (weight, edgeId, toVertex). Ties broken by edge id.
    struct HeapItem {
        double weight;
        int edgeId;
        int to;
        bool operator>(const HeapItem& other) const {
            if (weight != other.weight) {
                return weight > other.weight;
            }
            return edgeId > other.edgeId;
        }
    };

    DynArray<bool> inTree(n, false);
    int componentCount = 0;

    auto growFrom = [&](int root) {
        MinHeap<HeapItem> heap;
        inTree[root] = true;
        for (const AdjEntry& a : undirectedAdj[root]) {
            heap.push(HeapItem{graph.getEdge(a.edgeId)->weight, a.edgeId, a.to});
        }
        while (!heap.empty()) {
            const HeapItem top = heap.top();
            heap.pop();
            if (inTree[top.to]) {
                continue; // stale / non-crossing edge
            }
            inTree[top.to] = true;
            result.mstEdges.push_back(*graph.getEdge(top.edgeId));
            for (const AdjEntry& a : undirectedAdj[top.to]) {
                if (!inTree[a.to]) {
                    heap.push(HeapItem{graph.getEdge(a.edgeId)->weight, a.edgeId, a.to});
                }
            }
        }
    };

    const int first = graph.hasVertex(startVertexId) ? startVertexId : 0;
    growFrom(first);
    ++componentCount;
    for (int v = 0; v < n; ++v) {
        if (!inTree[v]) {
            growFrom(v);
            ++componentCount;
        }
    }

    // Documented rule: disconnected -> flag set, mstEdges = spanning forest.
    result.graphDisconnected = componentCount > 1;
    return result;
}

KruskalResult kruskal(const Graph& graph) {
    KruskalResult result;
    const int n = graph.getVertexCount();
    if (n == 0) {
        return result;
    }

    DynArray<Edge> sortedEdges;
    sortedEdges.reserve(graph.getEdges().size());
    for (const Edge& e : graph.getEdges()) {
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to) || e.from == e.to) {
            continue; // ignore invalid endpoints and self-loops
        }
        sortedEdges.push_back(e);
    }

    mergeSortEdges(sortedEdges, [](const Edge& a, const Edge& b) {
        if (a.weight != b.weight) {
            return a.weight < b.weight;
        }
        return a.id < b.id;
    });

    UnionFind uf(n);
    for (const Edge& e : sortedEdges) {
        if (uf.unite(e.from, e.to)) {
            result.mstEdges.push_back(e);
            if (static_cast<int>(result.mstEdges.size()) == n - 1) {
                break; // full spanning tree complete
            }
        }
    }

    // Matches PrimResult rule: disconnected -> flag set, mstEdges = spanning forest.
    result.graphDisconnected = uf.getComponentCount() > 1;
    return result;
}

TopoSortResult kahnTopoSort(const Graph& graph) {
    TopoSortResult result;
    const int n = graph.getVertexCount();
    if (n == 0) {
        return result;
    }

    DynArray<DynArray<int>> directedAdj(n);
    DynArray<int> inDegree(n, 0);

    for (const Edge& e : graph.getEdges()) {
        if (!e.directed) {
            // Undirected edge violates the DAG assumption.
            result.hasCycle = true;
            return result;
        }
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to)) {
            continue;
        }
        directedAdj[e.from].push_back(e.to);
        ++inDegree[e.to];
    }

    Queue<int> zeroInDegree;
    for (int v = 0; v < n; ++v) {
        if (inDegree[v] == 0) {
            zeroInDegree.push(v);
        }
    }

    result.order.reserve(n);
    while (!zeroInDegree.empty()) {
        const int u = zeroInDegree.front();
        zeroInDegree.pop();
        result.order.push_back(u);

        for (int v : directedAdj[u]) {
            if (--inDegree[v] == 0) {
                zeroInDegree.push(v);
            }
        }
    }

    if (static_cast<int>(result.order.size()) != n) {
        result.hasCycle = true;
        result.order.clear();
    }
    return result;
}

BipartiteResult checkBipartite(const Graph& graph) {
    BipartiteResult result;
    const int n = graph.getVertexCount();
    result.isBipartite = true;
    result.color.assign(n, -1);
    if (n == 0) {
        return result;
    }

    // Build undirected adjacency so 2-coloring checks both directions symmetrically.
    DynArray<DynArray<int>> undirectedAdj(n);
    for (const Edge& e : graph.getEdges()) {
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to)) {
            continue;
        }
        undirectedAdj[e.from].push_back(e.to);
        if (e.from != e.to) {
            undirectedAdj[e.to].push_back(e.from);
        }
    }

    Queue<int> q;
    for (int start = 0; start < n; ++start) {
        if (result.color[start] != -1) {
            continue;
        }
        result.color[start] = 0;
        q.push(start);

        while (!q.empty()) {
            const int u = q.front();
            q.pop();

            for (int v : undirectedAdj[u]) {
                if (result.color[v] == -1) {
                    result.color[v] = 1 - result.color[u];
                    q.push(v);
                } else if (result.color[v] == result.color[u]) {
                    result.isBipartite = false;
                }
            }
        }
    }

    return result;
}

namespace {

void bridgeArticulationDfs(int u,
                           int parentEdgeId,
                           bool isRoot,
                           const Graph& graph,
                           const DynArray<DynArray<AdjEntry>>& undirectedAdj,
                           int& timer,
                           DynArray<int>& disc,
                           DynArray<int>& low,
                           DynArray<bool>& isArticulation,
                           DynArray<Edge>& bridges) {
    disc[u] = low[u] = timer++;
    int dfsChildren = 0;

    for (const AdjEntry& entry : undirectedAdj[u]) {
        if (entry.edgeId == parentEdgeId) {
            continue;
        }
        const int v = entry.to;
        if (disc[v] != -1) {
            if (disc[v] < low[u]) {
                low[u] = disc[v];
            }
        } else {
            ++dfsChildren;
            bridgeArticulationDfs(v, entry.edgeId, false, graph, undirectedAdj,
                                  timer, disc, low, isArticulation, bridges);
            if (low[v] < low[u]) {
                low[u] = low[v];
            }
            if (low[v] > disc[u]) {
                const Edge* edge = graph.getEdge(entry.edgeId);
                if (edge) {
                    bridges.push_back(*edge);
                }
            }
            if (!isRoot && low[v] >= disc[u]) {
                isArticulation[u] = true;
            }
        }
    }

    if (isRoot && dfsChildren >= 2) {
        isArticulation[u] = true;
    }
}

struct ResidualEdge {
    int to;
    int rev;
    double cap;
};

} // namespace

BridgeArticulationResult findBridgesAndArticulationPoints(const Graph& graph) {
    BridgeArticulationResult result;
    const int n = graph.getVertexCount();
    if (n == 0) {
        return result;
    }

    DynArray<DynArray<AdjEntry>> undirectedAdj(n);
    for (const Edge& e : graph.getEdges()) {
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to) || e.from == e.to) {
            continue;
        }
        undirectedAdj[e.from].push_back(AdjEntry{e.to, e.id});
        undirectedAdj[e.to].push_back(AdjEntry{e.from, e.id});
    }

    DynArray<int> disc(n, -1);
    DynArray<int> low(n, -1);
    DynArray<bool> isArticulation(n, false);
    int timer = 0;

    for (int v = 0; v < n; ++v) {
        if (disc[v] == -1) {
            bridgeArticulationDfs(v, -1, true, graph, undirectedAdj,
                                  timer, disc, low, isArticulation, result.bridges);
        }
    }

    mergeSortEdges(result.bridges, [](const Edge& a, const Edge& b) {
        return a.id < b.id;
    });
    for (int v = 0; v < n; ++v) {
        if (isArticulation[v]) {
            result.articulationPoints.push_back(v);
        }
    }

    return result;
}

MaxFlowResult edmondsKarp(const Graph& graph, int sourceVertexId, int sinkVertexId) {
    MaxFlowResult result;
    const int n = graph.getVertexCount();
    if (n == 0 || !graph.hasVertex(sourceVertexId) || !graph.hasVertex(sinkVertexId) ||
        sourceVertexId == sinkVertexId) {
        return result;
    }

    DynArray<DynArray<ResidualEdge>> resAdj(n);
    for (const Edge& e : graph.getEdges()) {
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to) || e.from == e.to || e.capacity <= 0.0) {
            continue;
        }
        const int fwdIdx = static_cast<int>(resAdj[e.from].size());
        const int revIdx = static_cast<int>(resAdj[e.to].size());
        resAdj[e.from].push_back(ResidualEdge{e.to, revIdx, e.capacity});
        resAdj[e.to].push_back(ResidualEdge{e.from, fwdIdx, e.directed ? 0.0 : e.capacity});
    }

    const double kEps = 1e-9;
    DynArray<int> parentV(n, -1);
    DynArray<int> parentEdgeIdx(n, -1);

    while (true) {
        for (int i = 0; i < n; ++i) {
            parentV[i] = -1;
            parentEdgeIdx[i] = -1;
        }

        Queue<int> q;
        parentV[sourceVertexId] = sourceVertexId;
        q.push(sourceVertexId);

        while (!q.empty() && parentV[sinkVertexId] == -1) {
            const int u = q.front();
            q.pop();

            for (int i = 0; i < static_cast<int>(resAdj[u].size()); ++i) {
                const ResidualEdge& re = resAdj[u][i];
                if (parentV[re.to] == -1 && re.cap > kEps) {
                    parentV[re.to] = u;
                    parentEdgeIdx[re.to] = i;
                    q.push(re.to);
                    if (re.to == sinkVertexId) break;
                }
            }
        }

        if (parentV[sinkVertexId] == -1) {
            break; // No augmenting path remains
        }

        double bottleneck = std::numeric_limits<double>::infinity();
        for (int v = sinkVertexId; v != sourceVertexId; v = parentV[v]) {
            const int u = parentV[v];
            const ResidualEdge& re = resAdj[u][parentEdgeIdx[v]];
            if (re.cap < bottleneck) {
                bottleneck = re.cap;
            }
        }

        for (int v = sinkVertexId; v != sourceVertexId; v = parentV[v]) {
            const int u = parentV[v];
            ResidualEdge& fwd = resAdj[u][parentEdgeIdx[v]];
            ResidualEdge& rev = resAdj[v][fwd.rev];
            fwd.cap -= bottleneck;
            rev.cap += bottleneck;
        }
        result.maxFlowValue += bottleneck;
    }

    // Min-cut: BFS from source on final residual graph (cap > kEps)
    DynArray<bool> reachable(n, false);
    Queue<int> cutQ;
    reachable[sourceVertexId] = true;
    cutQ.push(sourceVertexId);
    while (!cutQ.empty()) {
        const int u = cutQ.front();
        cutQ.pop();
        for (const ResidualEdge& re : resAdj[u]) {
            if (!reachable[re.to] && re.cap > kEps) {
                reachable[re.to] = true;
                cutQ.push(re.to);
            }
        }
    }

    for (const Edge& e : graph.getEdges()) {
        if (!graph.hasVertex(e.from) || !graph.hasVertex(e.to) || e.capacity <= 0.0) {
            continue;
        }
        if (reachable[e.from] && !reachable[e.to]) {
            result.minCutEdges.push_back(e);
        }
    }

    return result;
}

} // namespace EscapeNetwork

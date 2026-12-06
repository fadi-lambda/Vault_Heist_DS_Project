# Vault Heist: Escape Network

### Data Structures Project Report (FAST-NUCES) — Deliverable 2 (Graphs & Network Algorithms)

**Engine:** C++20, SFML 3, CMake + Ninja + vcpkg (MSVC), GoogleTest  
**Targets:** `VaultHeist_EscapeNetwork`, `VaultHeistLauncher`, `EscapeNetwork_Tests`  
**Branch:** `deliverable2-escape-network` | **Date:** 6 Dec 2026

---

## 1. System Architecture

*Escape Network* extends *Vault Heist* into a 5-act, 10-mission graph-algorithm puzzle campaign (`Levels 1.1–5.2`). Every mission is loaded from a JSON data file (`escape_network/levels/level_A_M.json`), solved interactively on a graph canvas, animated step-by-step, and checked against an independent ground-truth validator.

### 1.1 Module Breakdown

| Layer | Module (`escape_network/include/`) | Responsibility |
|---|---|---|
| **Core Graph** | `Graph.h` / `Graph.cpp` | `Vertex`, `Edge`, `AdjEntry`, and `Graph` adjacency-list container; connectivity (`isConnected`, `getConnectedComponents`) and cycle detection (`hasCycle`). |
| **Algorithms** | `GraphAlgorithms.h` / `.cpp`, `UnionFind.h` / `.cpp` | All 10 graph algorithms (`bfsOrder`, `dfsOrder`, `dijkstra`, `bellmanFord`, `prim`, `kruskal`, `kahnTopoSort`, `checkBipartite`, `findBridgesAndArticulationPoints`, `edmondsKarp`) plus `UnionFind` (DSU) and `TraversalStep` snapshots. |
| **Mission Logic** | `Level1_1.h` – `Level5_2.h` | Per-mission reference solvers and answer verifiers decoupled from SFML. |
| **Data & Persistence** | `Json.h`, `LevelManager.h`, `SaveManager.h` | Hand-rolled JSON parser (zero external JSON dependency), level loader (`loadLevelById` / `loadLevelFromJson`), and plain-text campaign persistence (`escape_network_save.dat`, separate from D1's `savegame.dat`). |
| **Validation & Scoring** | `Validator.h`, `ScoreManager.h` | Independent step and submission validation (`validateStep`, `validateSubmission`, plus §7.1 standalone validators); route heat capacity $\lceil 1.5 \times \text{optimalCost} \rceil + 2$ and 0–3 star rating. |
| **State & Playback** | `StatePanel.h`, `SimStep` / `MissionSimulation` (`main.cpp`) | Pure-data `StatePanel` model (active algorithm, frontier, visited list, distances) and fixed-capacity `SimStep` / `MissionSimulation` step-playback controller (Run, Step, Restart, Submit). |
| **Presentation** | `Renderer.h` / `.cpp`, `main.cpp` | SFML 3 rendering (`drawGraph`, `drawCanvasGrid`, `hitTestVertex`, `hitTestEdge`), perpendicular edge-label collision nudging, and a 256-slot set-associative `TextCache` pool for 60+ FPS rendering. |

### 1.2 Decoupling Boundaries

1. **Algorithms Independent of GUI:** `Graph`, `GraphAlgorithms`, `UnionFind`, `Level1_1`–`Level5_2`, `LevelManager`, `ScoreManager`, and `StatePanel` have **zero `#include <SFML/...>` dependencies**. They link directly into the headless `EscapeNetwork_Tests` binary without SFML.
2. **Validator Independent of GUI & Rendering State:** `Validator` takes only `const Graph&` and raw player selection sequences (or C-style arrays in its §7.1 methods). It never reads `GraphVisuals`, `Renderer`, or UI state; instead it independently re-derives ground truth via the mission verifiers and structural invariants (e.g., verifying MST edge count, acyclicity, connectivity, and optimal total weight).
3. **Presentation Consumes Snapshots:** `main.cpp` translates algorithm outputs into `SimStep` visual-state snapshots (`VS_UNVISITED` through `VS_REJECTED`) and `StatePanelData`, which `Renderer` draws on a logical 1280×800 canvas scaled to the window via `sf::View`.

---

## 2. Graph Representation

The graph model in `Graph.h` uses an **adjacency-list** representation backed by contiguous arrays indexed by stable, monotonically assigned integer IDs:

```cpp
struct Vertex   { int id; std::string label; float x; float y; };
struct Edge     { int id; int from; int to; double weight; double capacity; bool directed; };
struct AdjEntry { int to; int edgeId; };
```

- **Storage:** `Graph` maintains `vertices` (`std::vector<Vertex>`), `edges` (`std::vector<Edge>`), and `adj` (`std::vector<std::vector<AdjEntry>>`).
- **Stable IDs:** `addVertex` assigns `id = nextVertexId++` (0-based) and appends a matching empty adjacency list to `adj`. `addEdge` validates both endpoints and assigns `id = nextEdgeId++`. Because vertices and edges are append-only during level construction, `vertices[vertexId]`, `adj[vertexId]`, and `edges[edgeId]` provide $O(1)$ direct lookup with no hash overhead.
- **Directed vs. Undirected Handling:** `addEdge(from, to, weight, capacity, directed)` always appends `AdjEntry{to, id}` to `adj[from]`. When `!directed && from != to`, it also appends the symmetric entry `AdjEntry{from, id}` to `adj[to]` sharing the **same `edgeId`**. Self-loops (`from == to`) are inserted once. Storing `edgeId` inside `AdjEntry` allows undirected DFS cycle detection (`hasCycleUndirectedDfs`) and Tarjan's bridge finder to skip the parent edge by `edgeId` rather than parent vertex ID, which handles parallel edges cleanly without false positives.
- **Unified Edge Schema:** Both `weight` (travel cost / tunnel cost) and `capacity` (escape flow capacity) live on `Edge`, allowing all 10 missions—from unweighted traversals to negative-weight Bellman-Ford and Edmonds-Karp flow networks—to share one `Graph` class and JSON schema.

---

## 3. Algorithm Approaches & Key Design Decisions

### 3.1 Breadth-First Search — BFS (`bfsOrder`, Level 1.2)
Uses a FIFO `std::queue<int>` and a `visited` boolean array. Vertices are marked visited upon enqueue to prevent duplicates. The overloaded form records a `TraversalStep` snapshot before and after each dequeue, capturing `currentVertexId`, queue contents (`frontierVertexIds`), and `visitedVertexIds` for the `StatePanel` and UI playback. Invalid start IDs return an empty vector and zero steps.

### 3.2 Depth-First Search — DFS (`dfsOrder`, Level 1.2)
Implemented iteratively with an explicit stack (`std::vector<int>`) so `TraversalStep` can expose the live stack (top first) to the `StatePanel`. Neighbors are pushed in reverse adjacency order so the first-listed neighbor is popped first, matching standard recursive DFS visitation order while avoiding call-stack overflow.

### 3.3 Dijkstra's Shortest Path (`dijkstra`, Level 2.1)
Uses a binary min-heap (`std::priority_queue` with `std::greater`) and lazy duplicate skipping (`if (d > dist[u]) continue`).  
**Design decision — Strict negative-weight rejection:** Before allocating heap state or running any relaxation, `dijkstra` scans every edge in `graph.getEdges()`. If any `e.weight < 0.0`, it returns immediately with `rejectedNegativeWeight = true` and empty `dist`/`prev` vectors (no partial run). Zero-weight edges are permitted. `extractPath` reconstructs `source -> target` via `prev` and returns empty if unreachable or rejected.

### 3.4 Bellman-Ford Shortest Path (`bellmanFord`, Level 2.2)
Runs $V - 1$ full relaxation passes over `graph.getEdges()` (respecting both directions for undirected edges), followed by a $V$-th detection pass. Edge weights are strictly read-only.  
**Design decision — Reachable-only negative cycle detection:** Relaxations only fire when `dist[u] != +inf`. Consequently, negative cycles in components **unreachable** from `sourceVertexId` remain at `+inf` and do **not** set `hasNegativeCycleReachableFromSource`. When a reachable negative cycle is detected, `extractPath` returns an empty vector because shortest paths are undefined.

### 3.5 Kruskal's MST + Union-Find (`kruskal`, `UnionFind`, Level 3.1)
`UnionFind` implements disjoint sets with **path compression** (`find`) and **union by rank** (`unite`), tracking `componentCount` and guarding out-of-range indices. `kruskal` copies all non-self-loop edges, sorts them deterministically by `(weight, id)`, and greedily accepts edges whose endpoints lie in different components until $V - 1$ edges are chosen or all edges are scanned.  
**Design decision — Disconnected-graph convention:** Shared identically with Prim: if the graph is disconnected, `graphDisconnected = true` and `mstEdges` returns the **minimum spanning forest** ($V - C$ edges for $C$ components). Connected graphs yield `graphDisconnected = false` and $V - 1$ edges; empty/single-vertex graphs yield 0 edges and `graphDisconnected = false`.

### 3.6 Prim's MST (`prim`, Level 3.2)
Uses a binary min-heap keyed on `(weight, edgeId, to)` and treats every edge as undirected. Growth starts at `startVertexId` (defaulting to `0` if out of range). To guarantee the exact same minimum-spanning-forest convention as Kruskal on disconnected graphs, an outer loop restarts Prim from each remaining unvisited vertex in ascending ID order and sets `graphDisconnected = true` if more than one component is seeded.

### 3.7 Kahn's Topological Sort (`kahnTopoSort`, Level 4.1)
Computes an `inDegree` array over all vertices, enqueues all zero-in-degree vertices in ID order, and repeatedly pops a vertex, appends it to `order`, and decrements neighbors' in-degrees.  
**Design decision — Directed-only & no partial output on cycles:** Any undirected edge (`!e.directed`) violates the DAG assumption (equivalent to a 2-cycle), so `kahnTopoSort` immediately returns `hasCycle = true` with an empty `order`. Likewise, if fewer than $V$ vertices are peeled when the queue empties, `hasCycle = true` and `order` is cleared so callers never mistake a partial prefix for a valid topological ordering. Because DAGs can have multiple valid orders, `Validator::validateTopologicalOrder` verifies every directed edge $(u, v)$ satisfies $\text{pos}[u] < \text{pos}[v]$ rather than comparing against a single hard-coded sequence.

### 3.8 Bipartite Check (`checkBipartite`, Level 4.2)
Performs BFS 2-coloring using `color[v] ∈ {-1, 0, 1}`.  
**Design decision — Full multi-component coverage:** An outer loop starts BFS from every uncolored vertex so disconnected graphs are fully colored. If an edge connects two same-colored vertices, `isBipartite` is set to `false` without aborting the remaining components, ensuring every vertex still receives a color in `{0, 1}` for diagnostic visualization.

### 3.9 Bridges & Articulation Points (`findBridgesAndArticulationPoints`, Level 5.1)
Implements Tarjan's single-pass DFS with discovery times `disc[u]` and low-link values `low[u]`. An undirected tree edge $(u, v)$ is a **bridge** iff `low[v] > disc[u]`. A non-root vertex $u$ is an **articulation point** iff some DFS child $v$ has `low[v] >= disc[u]`; a DFS root is an articulation point iff it has $\ge 2$ DFS tree children.  
**Design decisions:** (1) Iterates all unvisited vertices for disconnected graphs; (2) skips the incoming parent edge by **`edgeId`** (not vertex ID) so parallel edges between two vertices are never misclassified as bridges; (3) sorts output bridges by `edge.id` and articulation points by vertex ID for deterministic testing and validation.

### 3.10 Edmonds-Karp Maximum Flow (`edmondsKarp`, Level 5.2)
Builds a residual adjacency list `resAdj` where each original edge with `capacity > 0` creates a forward entry `(to, revIdx, capacity)` and a paired reverse entry `(from, fwdIdx, directed ? 0.0 : capacity)`. Each iteration runs BFS on residual edges with `cap > 1e-9` to find a shortest (fewest-hop) augmenting path from `source` to `sink`, computes the bottleneck capacity, and updates forward/reverse residuals.  
**Design decision — Min-cut extraction:** After no augmenting path remains, a final BFS from `source` over edges with `cap > 1e-9` identifies the reachable set $S$. Every original positive-capacity edge with `reachable[from] && !reachable[to]` is returned in `minCutEdges`, allowing direct verification of the Max-Flow Min-Cut theorem ($\text{maxFlowValue} = \sum_{e \in \text{minCut}} \text{cap}(e)$).

---

## 4. Algorithmic Complexity Analysis

All complexities below match the implemented data structures in `GraphAlgorithms.cpp` and `UnionFind.cpp`:

| Algorithm | Time Complexity | Space Complexity | Core Data Structure / Bound Justification |
|---|---|---|---|
| **BFS** | $O(V + E)$ | $O(V)$ | Each vertex enqueued once; each adjacency entry scanned at most twice (undirected) or once (directed). |
| **DFS** | $O(V + E)$ | $O(V)$ | Explicit stack visits each vertex once and examines every incident adjacency entry in $O(\deg(u))$. |
| **Dijkstra** | $O((V + E)\log V)$ | $O(V + E)$ | Binary min-heap (`priority_queue`); up to $E$ relaxations pushing entries in $O(\log V)$ each + $V$ extractions. |
| **Bellman-Ford** | $O(VE)$ | $O(V)$ | $V - 1$ relaxation passes plus $1$ negative-cycle detection pass, each scanning all $E$ edges. |
| **Kruskal + Union-Find** | $O(E \log E)$ | $O(V + E)$ | Sorting $E$ edges dominates in $O(E \log E)$; $O(E)$ DSU operations take $O(E \cdot \alpha(V))$ with path compression & union by rank. |
| **Prim** | $O(E \log V)$ | $O(V + E)$ | Binary min-heap over adjacency entries; each edge triggers at most one heap push and extract in $O(\log V)$. |
| **Kahn's Topological Sort** | $O(V + E)$ | $O(V)$ | Single pass computes in-degrees in $O(V + E)$; each vertex enters/leaves the queue once and decrements outgoing neighbors. |
| **Bipartite Check** | $O(V + E)$ | $O(V)$ | Multi-component BFS visits each vertex once and checks each edge's endpoint colors in $O(1)$. |
| **Bridges & Articulation Points** | $O(V + E)$ | $O(V)$ | Single Tarjan DFS traversal maintaining `disc[]` and `low[]` arrays across all components. |
| **Edmonds-Karp Max-Flow** | $O(VE^2)$ | $O(V + E)$ | Shortest-path BFS takes $O(E)$ per augmentation; at most $O(VE)$ augmentations occur because each edge can be critical at most $O(V/2)$ times. |

---

## 5. Testing & Execution Evidence

### 5.1 Automated Test Suite Summary
The GoogleTest suite (`EscapeNetwork_Tests.exe`, built from `escape_network/tests/GraphTests.cpp` and `GraphAlgorithmsTests.cpp`) executes **73 tests across 25 test suites** and passes **73 / 73** in **88 ms**:

- **Graph Primitives (9 tests):** empty, single-vertex, connected/disconnected undirected graphs, acyclic trees, undirected/directed cycles, and directed self-loops.
- **Traversals & StatePanel (7 tests):** BFS/DFS on connected, disconnected, single-vertex, and invalid-start graphs; step-by-step queue/stack `TraversalStep` verification and `StatePanel` model updates.
- **Shortest Paths (12 tests):** Dijkstra multi-path, unreachable vertex, zero-weight edges, and strict negative-weight rejection; Bellman-Ford negative weights without cycle, reachable negative cycle detection, unreachable negative cycle isolation, and unreachable vertices; plus predefined Levels 2.1 and 2.2.
- **MST & Union-Find (9 tests):** `UnionFind` bounds/unions; Prim and Kruskal on connected graphs (verifying $V - 1$ edges, connectivity, acyclicity, and identical weight `16.0`), disconnected forests ($V - C = 3$ edges, weight `7.0`, 3 components), and empty/single-vertex graphs; plus predefined Levels 3.1 and 3.2.
- **Ordering, Coloring, Vulnerability & Flow (19 tests):** Kahn's multi-order DAG acceptance, directed cycle/self-loop detection, and undirected rejection; Bipartite tree, even cycle, odd cycle, and multi-component conflict coloring; Bridges/AP on path, cycle, disconnected no-cut-vertex component, bowtie root, and parallel edges; Edmonds-Karp on Level 5.2 (`maxFlow = 19.0 = minCut`) and diamond backward-residual network (`maxFlow = 20.0 = minCut`).
- **Integration, Validation & Persistence (17 tests):** Loading all 10 JSON levels via `LevelManager`, missing-file error handling, `Validator` positive and negative checks across all 10 missions, `ScoreManager` route heat capacity and star tiers, and `SaveManager` round-trip plus corrupt/D1-header rejection.

Detailed Input / Expected / Actual / Pass-Fail records from the real test run are documented in **`escape_network/report/TestChecklist.md`**.

### 5.2 §7.2 Visual Execution Evidence Screenshots
All 10 algorithms have 4-stage execution screenshots (`a_initial`, `b_intermediate`, `c_final`, `d_validation` — **40 PNGs total**) captured directly from `VaultHeist_EscapeNetwork.exe` under `escape_network/report/`:

| Act & Folder | Algorithm(s) | Captured Evidence Files (4 Stages Each) |
|---|---|---|
| **Act 1** (`report/act1/`) | BFS, DFS | `bfs_{a_initial,b_intermediate,c_final,d_validation}.png`, `dfs_{a..d}.png` |
| **Act 2** (`report/act2/`) | Dijkstra, Bellman-Ford | `dijkstra_{a_initial,b_intermediate,c_final,d_validation}.png`, `bellman_ford_{a..d}.png` |
| **Act 3.1** (`report/act3_1/`) | Kruskal + Union-Find | `kruskal_{a_initial,b_intermediate,c_final,d_validation}.png` |
| **Act 3.2** (`report/act3_2/`) | Prim's MST | `prim_{a_initial,b_intermediate,c_final,d_validation}.png` |
| **Act 4** (`report/act4/`) | Kahn's Topo Sort, Bipartite | `kahn_{a_initial,b_intermediate,c_final,d_validation}.png`, `bipartite_{a..d}.png` |
| **Act 5** (`report/act5/`) | Bridges/AP, Edmonds-Karp | `bridges_ap_{a_initial,b_intermediate,c_final,d_validation}.png`, `edmonds_karp_{a..d}.png` |

---

## 6. Limitations & Spec-Aligned Simplifications

Several deliberate scope boundaries were kept in line with the Deliverable 2 specification's own allowances:

1. **No Camera Zoom/Pan or Force-Directed Graph Layout:** Every campaign level defines fixed, hand-authored `(x, y)` coordinates in its JSON file rendered on a logical 1280×800 canvas (stretched cleanly via `sf::View`). Edge-weight labels use automatic perpendicular collision nudging to prevent overlap, while full zoom/pan and force-directed physics layout were omitted as explicitly not required by the spec.
2. **Simple Step-Through Playback Instead of Event-Sourcing:** Rather than porting Deliverable 1's full `EventLog` / `AnimationController` scrubber and tweening pipeline, Deliverable 2 uses a lightweight snapshot array (`SimStep` / `MissionSimulation`, capacity 64 steps) supporting `Run`, `Step`, `Restart`, and `Submit`, which satisfies the spec's visualization requirement without coupling core algorithms to an event bus.
3. **Fixed-Capacity UI Buffers:** `SimStep` (`MAX_V = 32`, `MAX_E = 64`), `PlayerSelection` (`MAX_SEL = 64`), and `TextCache` (256 pooled `sf::Text` slots) use fixed capacities tailored to the 10 campaign missions (5–10 vertices each). The underlying `Graph` and `GraphAlgorithms` classes themselves have no fixed vertex/edge cap.
4. **Campaign-Focused Scope:** Deliverable 2 does not include a free-form graph editor sandbox or multi-source/multi-sink super-node UI; all 10 missions operate on their curated JSON networks, with full edge-case testing (disconnected forests, negative cycles, parallel edges, backward residuals) covered by the 73-test GoogleTest suite.

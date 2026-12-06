# Deliverable 2 — Escape Network: Unit Test Checklist & Execution Report

**Executable:** `out/build/x64-debug/escape_network/tests/EscapeNetwork_Tests.exe`  
**Framework:** GoogleTest (`GTest::gtest_main`, C++20, MSVC)  
**Test Sources:** `escape_network/tests/GraphTests.cpp`, `escape_network/tests/GraphAlgorithmsTests.cpp`  
**Run Summary:** **73 / 73 tests PASSED** across **25 test suites** in **88 ms** (0 failed, 0 skipped).

---

## 1. Required Minimum Test Cases (Spec §7)

Every input, expected result, and observed result below is taken directly from `escape_network/tests/` and the actual execution of `EscapeNetwork_Tests.exe`.

| # | Category & Case | GTest Name | Input | Expected | Actual | Pass/Fail |
|---|---|---|---|---|---|---|
| 1 | **BFS/DFS — Connected** | `EscapeNetworkTraversalTest.BfsDfsOnConnectedGraph` | 6-vertex undirected tree `0-1, 0-2, 1-3, 1-4, 2-5`; `start = 0` | BFS: `[0, 1, 2, 3, 4, 5]`; DFS: `[0, 1, 3, 4, 2, 5]` | BFS: `[0, 1, 2, 3, 4, 5]`; DFS: `[0, 1, 3, 4, 2, 5]` (0 ms) | **PASS** |
| 2 | **BFS/DFS — Disconnected** | `EscapeNetworkTraversalTest.BfsDfsOnDisconnectedGraph` | 5-vertex undirected graph `{0-1}, {2-3}, {4}` | `bfs(0)=[0,1]`, `dfs(2)=[2,3]`, `bfs(4)=[4]`, `dfs(4)=[4]` | `bfs(0)=[0,1]`, `dfs(2)=[2,3]`, `bfs(4)=[4]`, `dfs(4)=[4]` (0 ms) | **PASS** |
| 3 | **BFS/DFS — Single Vertex** | `EscapeNetworkTraversalTest.BfsDfsOnSingleVertexGraph` | 1-vertex graph `{0}`, 0 edges; `start = 0` | BFS & DFS order `[0]`, 2 step snapshots each, final frontier empty | Order `[0]`, `steps.size()==2`, final frontier empty, `visited==[0]` (0 ms) | **PASS** |
| 4 | **Dijkstra — Multi-Path** | `EscapeNetworkDijkstraTest.MultiPathGraphPicksShortest` | 4 vertices; undirected edges `(0,1,4), (0,2,1), (2,1,2), (1,3,1), (2,3,5)`; `src = 0` | `dist=[0, 3, 1, 4]`, `prev[0]=-1`, path `0->3 = [0, 2, 1, 3]`, `rejectedNegativeWeight=false` | `dist=[0, 3, 1, 4]`, `prev[0]=-1`, `extractPath(3)=[0, 2, 1, 3]`, `rejected=false` (0 ms) | **PASS** |
| 5 | **Dijkstra — Unreachable** | `EscapeNetworkDijkstraTest.UnreachableVertex` | 3 vertices; directed edges `0->1 (2.0)`, `2->0 (1.0)`; `src = 0` | `dist[1]=2.0`, `dist[2]=+inf`, `prev[2]=-1`, `extractPath(2)=[]` | `dist[1]=2.0`, `dist[2]=+inf`, `prev[2]=-1`, `extractPath(2)=[]` (0 ms) | **PASS** |
| 6 | **Dijkstra — Zero-Weight** | `EscapeNetworkDijkstraTest.ZeroWeightEdges` | 3 vertices; edges `(0,1,0.0), (1,2,0.0), (0,2,1.0)`; `src = 0` | `dist[1]=0.0`, `dist[2]=0.0`, path `0->2 = [0, 1, 2]`, `rejected=false` | `dist[1]=0.0`, `dist[2]=0.0`, `extractPath(2)=[0, 1, 2]`, `rejected=false` (0 ms) | **PASS** |
| 7 | **Dijkstra — Negative-Weight Rejection** | `EscapeNetworkDijkstraTest.NegativeWeightIsRejectedWithoutRunning` | 3 vertices; edges `(0,1,2.0), (1,2,-1.0)`; `src = 0` | `rejectedNegativeWeight=true`, `dist=[]`, `prev=[]` (no partial run), `extractPath(1)=[]` | `rejectedNegativeWeight=true`, `dist=[]`, `prev=[]`, `extractPath(1)=[]` (0 ms) | **PASS** |
| 8 | **Bellman-Ford — Negative, No Cycle** | `EscapeNetworkBellmanFordTest.NegativeWeightsNoCycle` | 5 vertices; directed `0->1(6), 0->2(7), 1->3(5), 2->1(-3), 2->4(9), 3->4(-2)`; `src = 0` | `hasNegCycle=false`, `dist=[0, 4, 7, 9, 7]`, path `0->4=[0, 2, 1, 3, 4]`, edge weights unchanged | `hasNegCycle=false`, `dist=[0, 4, 7, 9, 7]`, `extractPath(4)=[0, 2, 1, 3, 4]`, weights untouched (0 ms) | **PASS** |
| 9 | **Bellman-Ford — Reachable Cycle** | `EscapeNetworkBellmanFordTest.DetectsReachableNegativeCycle` | 4 vertices; directed `0->1(1), 1->2(2), 2->1(-4), 2->3(1)` (cycle `1->2->1` weight `-2`); `src = 0` | `hasNegativeCycleReachableFromSource=true`, `extractPath(3)=[]` | `hasNegativeCycleReachableFromSource=true`, `extractPath(3)=[]` (0 ms) | **PASS** |
| 10 | **Bellman-Ford — Unreachable Cycle** | `EscapeNetworkBellmanFordTest.IgnoresUnreachableNegativeCycle` | 5 vertices; `0->1(2), 1->2(-1)`, plus unreachable cycle `3->4(1), 4->3(-4)` (weight `-3`) and `3->0(1)`; `src = 0` | `hasNegativeCycleReachableFromSource=false`, `dist[2]=1.0`, `dist[3]=dist[4]=+inf`, path `0->2=[0, 1, 2]` | `hasNegativeCycleReachableFromSource=false`, `dist[2]=1.0`, `dist[3]=dist[4]=+inf`, `extractPath(2)=[0, 1, 2]` (0 ms) | **PASS** |
| 11 | **MST (Prim) — Connected** | `EscapeNetworkPrimTest.ConnectedGraphProducesSpanningTree` | 5 vertices; undirected `(0,1,2), (0,3,6), (1,2,3), (1,3,8), (1,4,5), (2,4,7), (3,4,9)`; `start = 0` | `graphDisconnected=false`, `V-1=4` edges, total weight `16.0`, acyclic, 1 connected component | `graphDisconnected=false`, `4` edges, weight `16.0`, `isAcyclic==true`, `components==1` (0 ms) | **PASS** |
| 12 | **MST (Kruskal) — Connected** | `EscapeNetworkKruskalTest.ConnectedGraphMatchesPrimAndIsAcyclic` | Same 5-vertex connected weighted graph as #11 | `graphDisconnected=false`, `V-1=4` edges, total weight `16.0` (matches Prim), acyclic, 1 component | `graphDisconnected=false`, `4` edges, weight `16.0` (matches Prim), `isAcyclic==true`, `components==1` (0 ms) | **PASS** |
| 13 | **MST (Prim & Kruskal) — Disconnected** | `EscapeNetworkPrimTest.DisconnectedGraphReturnsFlaggedForest` & `EscapeNetworkKruskalTest.DisconnectedGraphMatchesPrimForestBehavior` | 6 vertices, 3 components: `{0-1(1), 1-2(2), 0-2(5)}`, `{3-4(4)}`, `{5}` | `graphDisconnected=true`, `V-C=3` edges, forest weight `7.0`, acyclic, 3 components (Prim == Kruskal) | `graphDisconnected=true`, `3` edges, weight `7.0`, `isAcyclic==true`, `components==3` for both (0 ms) | **PASS** |
| 14 | **Topological Sort — DAG Multi-Order** | `EscapeNetworkKahnTopoSortTest.MultipleValidTopologicalOrdersAccepted` | 5-vertex DAG: `0->2, 1->2, 1->3, 2->4, 3->4` | `hasCycle=false`, `order.size()==5`, Kahn's output valid; alternate valid orders `[1,3,0,2,4]` & `[1,0,3,2,4]` accepted; invalid `[2,0,1,3,4]` rejected | `hasCycle=false`, `order.size()==5`, Kahn's order & both alternates accepted, invalid/duplicate/short orders rejected (0 ms) | **PASS** |
| 15 | **Topological Sort — Cycle & Self-Loop** | `EscapeNetworkKahnTopoSortTest.DetectsDirectedCycleAndSelfLoop` | (a) 4-vertex directed cycle `0->1->2->0`, `2->3`; (b) 2-vertex self-loop `0->1, 1->1` | `hasCycle=true`, `order=[]` for both graphs | `hasCycle=true`, `order=[]` for both graphs (0 ms) | **PASS** |
| 16 | **Bipartite — Tree & Even Cycle** | `EscapeNetworkBipartiteTest.TreeAndEvenCycleAreBipartite` | (a) 6-vertex connected tree; (b) 6-vertex even cycle `C6` | `isBipartite=true`, valid 2-coloring in `{0,1}` for every vertex, `verifyCrewSplit==true` | `isBipartite=true`, all colors in `{0,1}`, `verifyCrewSplit==true` for both (0 ms) | **PASS** |
| 17 | **Bipartite — Odd Cycle** | `EscapeNetworkBipartiteTest.OddCycleIsNotBipartite` & `OddCycleDetectsConflict` | (a) 5-vertex odd cycle `C5`; (b) 3-vertex triangle `C3` | `isBipartite=false`, `verifyCrewSplit==false`, `Validator::validateBipartite==false` | `isBipartite=false`, `verifyCrewSplit==false`, `Validator::validateBipartite==false` (0 ms) | **PASS** |
| 18 | **Bridges/AP — Path** | `EscapeNetworkBridgeArticulationTest.SimplePathAllEdgesAreBridgesAndInternalVerticesAreAPs` | 4-vertex path `0 - 1 - 2 - 3` (edges `e0, e1, e2`) | 3 bridges `[e0, e1, e2]`; articulation points `[1, 2]` | 3 bridges `[e0, e1, e2]`; articulation points `[1, 2]` (0 ms) | **PASS** |
| 19 | **Bridges/AP — Cycle** | `EscapeNetworkBridgeArticulationTest.CycleHasNoBridgesAndNoArticulationPoints` | 4-vertex cycle `0 - 1 - 2 - 3 - 0` | 0 bridges `[]`; 0 articulation points `[]` | `bridges=[]`, `articulationPoints=[]` (0 ms) | **PASS** |
| 20 | **Bridges/AP — No Cut Vertex** | `EscapeNetworkBridgeArticulationTest.DisconnectedNoCutVertexWithBridgeComponent` | 5 vertices: triangle `0-1-2-0` + isolated edge `3-4` (`bridgeId`) | 0 articulation points `[]`; 1 bridge `[bridgeId]` | `articulationPoints=[]`, `bridges=[bridgeId]` (0 ms) | **PASS** |
| 21 | **Bridges/AP — Root & Parallel Edges** | `EscapeNetworkBridgeArticulationTest.RootWithMultipleChildrenAndParallelEdges` | (a) Bowtie at root `0` (`0-1-2-0`, `0-3-4-0`); (b) parallel edges `(0,1),(0,1)` + edge `(1,2)` | (a) 0 bridges, AP `[0]`; (b) 1 bridge `(1,2)`, AP `[1]` | (a) `bridges=[]`, `AP=[0]`; (b) `bridges=[(1,2)]`, `AP=[1]` (0 ms) | **PASS** |
| 22 | **Max-Flow — Multi-Augmenting Path & Min-Cut** | `EscapeNetworkMaxFlowTest.Level5_2MultipleAugmentingPathsAndMinCutEquality` | Predefined `level_5_2.json` directed capacity network (`src = 0`, `sink = 5`) | `maxFlowValue == 19.0`, `minCutEdges` non-empty, `sum(minCut.capacity) == 19.0`, `verifyEscapeCapacity==true` | `maxFlowValue == 19.0`, `minCutSum == 19.0`, `verifyEscapeCapacity(19.0)==true`, `verifyEscapeCapacity(18.0)==false` (1 ms) | **PASS** |
| 23 | **Max-Flow — Backward Residual & Min-Cut** | `EscapeNetworkMaxFlowTest.DiamondWithCrossEdgeUsesBackwardResidualAndMatchesMinCut` | 4-vertex diamond: `0->1(10), 0->2(10), 1->2(1), 1->3(10), 2->3(10)`; `src=0, sink=3` | `maxFlowValue == 20.0`, `sum(minCut.capacity) == 20.0` (requires backward residual push) | `maxFlowValue == 20.0`, `minCutSum == 20.0` (0 ms) | **PASS** |

---

## 2. Full Test Suite Breakdown (73 Tests / 25 Suites)

Beyond the 23 core algorithmic cases above, `EscapeNetwork_Tests.exe` verifies graph primitives, JSON level loading, mission-specific reference solvers, independent validation, scoring, state panel updates, and save-file persistence:

| Suite Group | Test Suites | Tests | Status | Time |
|---|---|---|---|---|
| Core `Graph` representation (empty, single, connected, disconnected, cycles, self-loop) | `EscapeNetworkGraphTest` | 9 | 9/9 PASS | 1 ms |
| Traversal (`bfsOrder`, `dfsOrder`, invalid start, queue/stack `TraversalStep`) | `EscapeNetworkTraversalTest` | 6 | 6/6 PASS | 1 ms |
| Shortest Paths (`dijkstra`, `bellmanFord`, unreachable, negative cycles) | `EscapeNetworkDijkstraTest`, `EscapeNetworkBellmanFordTest` | 8 | 8/8 PASS | 0 ms |
| Spanning Trees & DSU (`UnionFind`, `prim`, `kruskal`) | `EscapeNetworkUnionFindTest`, `EscapeNetworkPrimTest`, `EscapeNetworkKruskalTest` | 7 | 7/7 PASS | 0 ms |
| Ordering & Coloring (`kahnTopoSort`, `checkBipartite`) | `EscapeNetworkKahnTopoSortTest`, `EscapeNetworkBipartiteTest` | 9 | 9/9 PASS | 1 ms |
| Vulnerability & Flow (`findBridgesAndArticulationPoints`, `edmondsKarp`) | `EscapeNetworkBridgeArticulationTest`, `EscapeNetworkMaxFlowTest` | 6 | 6/6 PASS | 2 ms |
| Predefined Mission Solvers (Levels 1.1–5.1; 5.2 covered in MaxFlow suite) | `EscapeNetworkLevel1_1Test` .. `EscapeNetworkLevel5_1Test` | 12 | 12/12 PASS | 9 ms |
| Level JSON Loader (`LevelManager` — all 10 JSON files + missing-file error) | `EscapeNetworkLevelManagerTest` | 4 | 4/4 PASS | 19 ms |
| Independent `Validator` (all 10 missions: valid acceptance + wrong-selection rejection) | `EscapeNetworkValidatorTest` | 9 | 9/9 PASS | 30 ms |
| `ScoreManager`, `StatePanel`, `SaveManager` (round-trip + corrupt/D1-header rejection) | `EscapeNetworkSkeletonsTest`, `EscapeNetworkStatePanelTest`, `EscapeNetworkSaveManagerTest` | 3 | 3/3 PASS | 11 ms |
| **Total** | **25 test suites** | **73** | **73 / 73 PASS** | **88 ms** |

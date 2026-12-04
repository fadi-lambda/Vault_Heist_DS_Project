#include <gtest/gtest.h>

#include "Graph.h"
#include "GraphAlgorithms.h"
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
#include "LevelManager.h"
#include "SaveManager.h"
#include "ScoreManager.h"
#include "Validator.h"
#include <cstdio>
#include <fstream>

#include <algorithm>
#include <string>
#include <vector>

using namespace EscapeNetwork;

// =============================================================================
// Graph Connectivity & Components
// =============================================================================

TEST(EscapeNetworkGraphTest, EmptyGraphConnectivityAndCycle) {
    Graph g;
    EXPECT_TRUE(g.isConnected());
    EXPECT_TRUE(g.getConnectedComponents().empty());
    EXPECT_FALSE(g.hasCycle());
}

TEST(EscapeNetworkGraphTest, SingleVertexGraph) {
    Graph g;
    int v0 = g.addVertex("Vault", 100.0f, 100.0f);
    EXPECT_EQ(v0, 0);
    EXPECT_TRUE(g.isConnected());
    EXPECT_FALSE(g.hasCycle());

    auto comps = g.getConnectedComponents();
    ASSERT_EQ(comps.size(), 1u);
    EXPECT_EQ(comps[0], std::vector<int>({0}));
}

TEST(EscapeNetworkGraphTest, ConnectedUndirectedGraph) {
    Graph g;
    for (int i = 0; i < 4; ++i) {
        g.addVertex("V" + std::to_string(i), static_cast<float>(i * 100), 0.0f);
    }
    g.addEdge(0, 1, 1.0, 0.0, false);
    g.addEdge(1, 2, 1.0, 0.0, false);
    g.addEdge(2, 3, 1.0, 0.0, false);

    EXPECT_TRUE(g.isConnected());
    auto comps = g.getConnectedComponents();
    ASSERT_EQ(comps.size(), 1u);
    EXPECT_EQ(comps[0].size(), 4u);
}

TEST(EscapeNetworkGraphTest, DisconnectedUndirectedGraph) {
    Graph g;
    for (int i = 0; i < 5; ++i) {
        g.addVertex("V" + std::to_string(i), static_cast<float>(i * 100), 0.0f);
    }
    // Component 1: {0, 1}
    g.addEdge(0, 1, 1.0, 0.0, false);
    // Component 2: {2, 3}
    g.addEdge(2, 3, 1.0, 0.0, false);
    // Component 3: {4} isolated

    EXPECT_FALSE(g.isConnected());
    auto comps = g.getConnectedComponents();
    ASSERT_EQ(comps.size(), 3u);
    EXPECT_EQ(comps[0], std::vector<int>({0, 1}));
    EXPECT_EQ(comps[1], std::vector<int>({2, 3}));
    EXPECT_EQ(comps[2], std::vector<int>({4}));
}

// =============================================================================
// Cycle Detection (Undirected & Directed)
// =============================================================================

TEST(EscapeNetworkGraphTest, UndirectedAcyclicTree) {
    Graph g;
    for (int i = 0; i < 4; ++i) {
        g.addVertex("V" + std::to_string(i), 0.0f, 0.0f);
    }
    g.addEdge(0, 1, 1.0, 0.0, false);
    g.addEdge(0, 2, 1.0, 0.0, false);
    g.addEdge(1, 3, 1.0, 0.0, false);

    EXPECT_FALSE(g.hasCycle());
}

TEST(EscapeNetworkGraphTest, UndirectedCyclicGraph) {
    Graph g;
    for (int i = 0; i < 4; ++i) {
        g.addVertex("V" + std::to_string(i), 0.0f, 0.0f);
    }
    g.addEdge(0, 1, 1.0, 0.0, false);
    g.addEdge(1, 2, 1.0, 0.0, false);
    g.addEdge(2, 0, 1.0, 0.0, false); // forms triangle 0-1-2
    // vertex 3 is disconnected

    EXPECT_FALSE(g.isConnected());
    EXPECT_TRUE(g.hasCycle());
}

TEST(EscapeNetworkGraphTest, DirectedAcyclicGraph) {
    // Diamond DAG: 0 -> 1 -> 3 and 0 -> 2 -> 3 (acyclic!)
    Graph g;
    for (int i = 0; i < 4; ++i) {
        g.addVertex("V" + std::to_string(i), 0.0f, 0.0f);
    }
    g.addEdge(0, 1, 1.0, 0.0, true);
    g.addEdge(0, 2, 1.0, 0.0, true);
    g.addEdge(1, 3, 1.0, 0.0, true);
    g.addEdge(2, 3, 1.0, 0.0, true);

    EXPECT_TRUE(g.isConnected());
    EXPECT_FALSE(g.hasCycle());
}

TEST(EscapeNetworkGraphTest, DirectedCyclicGraph) {
    Graph g;
    for (int i = 0; i < 4; ++i) {
        g.addVertex("V" + std::to_string(i), 0.0f, 0.0f);
    }
    g.addEdge(0, 1, 1.0, 0.0, true);
    g.addEdge(1, 2, 1.0, 0.0, true);
    g.addEdge(2, 3, 1.0, 0.0, true);
    g.addEdge(3, 1, 1.0, 0.0, true); // back edge 3 -> 1

    EXPECT_TRUE(g.hasCycle());
}

TEST(EscapeNetworkGraphTest, DirectedSelfLoopIsCycle) {
    Graph g;
    g.addVertex("Self", 0.0f, 0.0f);
    g.addEdge(0, 0, 1.0, 0.0, true);
    EXPECT_TRUE(g.hasCycle());
}

// =============================================================================
// Level 1.1 ("Map the City") Pure Logic
// =============================================================================

TEST(EscapeNetworkLevel1_1Test, InspectsGraphRepresentation) {
    Graph g;
    g.addVertex("Vault", 100.0f, 100.0f);
    g.addVertex("Alley", 200.0f, 100.0f);
    g.addVertex("Exit",  300.0f, 100.0f);
    g.addEdge(0, 1, 4.0, 0.0, false);
    g.addEdge(1, 2, 5.0, 0.0, false);

    EXPECT_EQ(Level1_1::getVertexCount(g), 3);
    EXPECT_EQ(Level1_1::getEdgeCount(g), 2);

    DegreeInfo deg1 = Level1_1::getDegreeInfo(g, 1);
    EXPECT_EQ(deg1.vertexId, 1);
    EXPECT_EQ(deg1.degree, 2);
    EXPECT_EQ(deg1.neighborIds, std::vector<int>({0, 2}));

    DegreeInfo invalid = Level1_1::getDegreeInfo(g, 99);
    EXPECT_EQ(invalid.vertexId, 99);
    EXPECT_EQ(invalid.degree, 0);
    EXPECT_TRUE(invalid.neighborIds.empty());

    std::vector<AdjListRow> dump = Level1_1::getAdjacencyListDump(g);
    ASSERT_EQ(dump.size(), 3u);
    EXPECT_EQ(dump[0].label, "Vault");
    EXPECT_EQ(dump[0].neighborIds, std::vector<int>({1}));
    EXPECT_EQ(dump[1].neighborIds, std::vector<int>({0, 2}));
    EXPECT_EQ(dump[2].neighborIds, std::vector<int>({1}));

    GraphSummary summary = Level1_1::getSummary(g);
    EXPECT_EQ(summary.vertexCount, 3);
    EXPECT_EQ(summary.edgeCount, 2);
    EXPECT_TRUE(summary.connected);
    EXPECT_FALSE(summary.hasCycle);
}

// =============================================================================
// LevelManager + level_1_1.json
// =============================================================================

TEST(EscapeNetworkLevelManagerTest, LoadsLevel1_1Json) {
    LevelManager manager;
    Graph graph;
    LevelMetadata meta;
    std::string err;

    ASSERT_TRUE(manager.loadLevelById(11, graph, meta, err)) << err;
    EXPECT_EQ(meta.levelId, 11);
    EXPECT_EQ(meta.act, 1);
    EXPECT_EQ(meta.title, "1.1 Map the City");
    EXPECT_FALSE(meta.objective.empty());
    EXPECT_FALSE(meta.hints.empty());

    EXPECT_EQ(graph.getVertexCount(), 6);
    EXPECT_EQ(graph.getEdgeCount(), 8);
    EXPECT_TRUE(graph.isConnected());
    EXPECT_TRUE(graph.hasCycle());

    const Vertex* v0 = graph.getVertex(0);
    ASSERT_NE(v0, nullptr);
    EXPECT_EQ(v0->label, "Vault Gate");
    EXPECT_FLOAT_EQ(v0->x, 160.0f);
    EXPECT_FLOAT_EQ(v0->y, 260.0f);

    DegreeInfo d0 = Level1_1::getDegreeInfo(graph, 0);
    EXPECT_EQ(d0.degree, 2);
}

TEST(EscapeNetworkLevelManagerTest, FailsGracefullyOnMissingFile) {
    LevelManager manager;
    Graph graph;
    std::string err;

    EXPECT_FALSE(manager.loadLevelFromJson("nonexistent_level.json", graph, err));
    EXPECT_FALSE(err.empty());
}

// =============================================================================
// Skeletons (ScoreManager & Validator)
// =============================================================================

TEST(EscapeNetworkSkeletonsTest, ScoreManagerAndValidatorShellsCompileAndReset) {
    ScoreManager score;
    EXPECT_EQ(score.getMistakeCount(), 0);
    score.recordMistake();
    EXPECT_EQ(score.getMistakeCount(), 1);
    score.reset();
    EXPECT_EQ(score.getMistakeCount(), 0);
    EXPECT_EQ(score.calculateStars(10, 10), 3);
    EXPECT_EQ(ScoreManager::computeRouteHeatCapacity(11.0), 19); // ceil(1.5 * 11) + 2 = 17 + 2 = 19
    EXPECT_EQ(score.calculateRouteStars(11.0, 11.0, 11, 19, true), 3);
    score.recordMistake();
    EXPECT_EQ(score.calculateRouteStars(11.0, 13.0, 13, 19, true), 2);
    EXPECT_EQ(score.calculateNonRouteStars(true, 3), 2);
    EXPECT_EQ(score.calculateRouteStars(11.0, 11.0, 20, 19, true), 0);

    Validator validator;
    Graph g;
    ValidationResult stepRes = validator.validateStep(g, 0);
    EXPECT_FALSE(stepRes.valid);
    ValidationResult subRes = validator.validateSubmission(g, {0});
    EXPECT_FALSE(subRes.valid);
    validator.reset();
}

TEST(EscapeNetworkLevelManagerTest, AllTenPredefinedLevelsLoadCleanly) {
    LevelManager manager;
    const int levelIds[10] = { 11, 12, 21, 22, 31, 32, 41, 42, 51, 52 };
    for (int id : levelIds) {
        Graph g;
        LevelMetadata meta;
        std::string err;
        EXPECT_TRUE(manager.loadLevelById(id, g, meta, err)) << "Level " << id << " failed: " << err;
        EXPECT_EQ(meta.levelId, id);
        EXPECT_FALSE(meta.title.empty());
        EXPECT_GE(g.getVertexCount(), 5);
        EXPECT_GE(g.getEdgeCount(), 5);
    }
}

// =============================================================================
// Day 4-6: Bipartite Check (Level 4.2) & Independent Validators
// =============================================================================

TEST(EscapeNetworkBipartiteTest, Level4_2EvenCycleIsBipartite) {
    Graph g;
    LevelMetadata meta;
    std::string err;
    ASSERT_TRUE(Level4_2::loadPredefinedGraph(g, meta, err)) << err;

    CrewAssignmentReport rep = Level4_2::checkCrewAssignment(g);
    EXPECT_TRUE(rep.isBipartite);
    ASSERT_EQ(static_cast<int>(rep.color.size()), g.getVertexCount());
    EXPECT_TRUE(Level4_2::verifyCrewSplit(g, rep.color));

    Validator validator;
    EXPECT_TRUE(validator.validateBipartite(g, &rep.color[0], static_cast<int>(rep.color.size())).valid);
}

TEST(EscapeNetworkBipartiteTest, OddCycleDetectsConflict) {
    Graph g;
    for (int i = 0; i < 3; ++i) g.addVertex("V" + std::to_string(i), 0.f, 0.f);
    g.addEdge(0, 1, 1.0, 0.0, false);
    g.addEdge(1, 2, 1.0, 0.0, false);
    g.addEdge(2, 0, 1.0, 0.0, false);

    CrewAssignmentReport rep = Level4_2::checkCrewAssignment(g);
    EXPECT_FALSE(rep.isBipartite);

    std::vector<int> badColors = { 0, 1, 0 };
    EXPECT_FALSE(Level4_2::verifyCrewSplit(g, badColors));
    Validator validator;
    EXPECT_FALSE(validator.validateBipartite(g, &badColors[0], 3).valid);
}

TEST(EscapeNetworkValidatorTest, ValidatesPrimMSTAndRejectsCyclesOrWrongWeight) {
    Graph g;
    LevelMetadata meta;
    std::string err;
    ASSERT_TRUE(Level3_2::loadPredefinedGraph(g, meta, err)) << err;

    PowerGridReport rep = Level3_2::computePowerGrid(g, 0);
    ASSERT_FALSE(rep.graphDisconnected);
    int edgeIds[16];
    int eCount = 0;
    for (std::size_t i = 0; i < rep.mstEdges.size() && eCount < 16; ++i) {
        edgeIds[eCount++] = rep.mstEdges[i].id;
    }

    Validator validator;
    EXPECT_TRUE(validator.validateMST(g, edgeIds, eCount, rep.totalWeight).valid);
    EXPECT_FALSE(validator.validateMST(g, edgeIds, eCount, rep.totalWeight + 5.0).valid);
    EXPECT_FALSE(validator.validateMST(g, edgeIds, eCount - 1, rep.totalWeight).valid);
}

TEST(EscapeNetworkValidatorTest, ValidatesTopologicalOrderAndRejectsBackwardsEdge) {
    Graph g;
    LevelMetadata meta;
    std::string err;
    ASSERT_TRUE(Level4_1::loadPredefinedGraph(g, meta, err)) << err;

    HeistScheduleReport rep = Level4_1::computeSchedule(g);
    ASSERT_FALSE(rep.hasCycle);
    ASSERT_EQ(static_cast<int>(rep.order.size()), g.getVertexCount());

    Validator validator;
    EXPECT_TRUE(validator.validateTopologicalOrder(g, &rep.order[0], static_cast<int>(rep.order.size())).valid);

    // Reverse order violates directed prerequisites
    int rev[16];
    int n = static_cast<int>(rep.order.size());
    for (int i = 0; i < n; ++i) rev[i] = rep.order[n - 1 - i];
    EXPECT_FALSE(validator.validateTopologicalOrder(g, rev, n).valid);
}

// =============================================================================
// Edmonds-Karp Max Flow (Act 5.2) & Max-Flow == Min-Cut Equality
// =============================================================================

TEST(EscapeNetworkMaxFlowTest, Level5_2MultipleAugmentingPathsAndMinCutEquality) {
    Graph g;
    LevelMetadata meta;
    std::string err;
    ASSERT_TRUE(Level5_2::loadPredefinedGraph(g, meta, err)) << err;

    EscapeCapacityReport rep = Level5_2::computeEscapeCapacity(
        g, Level5_2::DEFAULT_SOURCE_VERTEX, Level5_2::DEFAULT_TARGET_VERTEX);
    EXPECT_DOUBLE_EQ(rep.maxFlowValue, 19.0);
    ASSERT_FALSE(rep.minCutEdges.empty());

    double minCutSum = 0.0;
    std::vector<int> cutIds;
    for (const Edge& e : rep.minCutEdges) {
        minCutSum += e.capacity;
        cutIds.push_back(e.id);
    }
    EXPECT_DOUBLE_EQ(rep.maxFlowValue, minCutSum) << "Max-flow must equal summed min-cut capacity!";
    EXPECT_TRUE(Level5_2::verifyEscapeCapacity(
        g, Level5_2::DEFAULT_SOURCE_VERTEX, Level5_2::DEFAULT_TARGET_VERTEX, rep.maxFlowValue, cutIds));
    EXPECT_FALSE(Level5_2::verifyEscapeCapacity(
        g, Level5_2::DEFAULT_SOURCE_VERTEX, Level5_2::DEFAULT_TARGET_VERTEX, rep.maxFlowValue - 1.0, cutIds));
}

TEST(EscapeNetworkMaxFlowTest, DiamondWithCrossEdgeUsesBackwardResidualAndMatchesMinCut) {
    // Classic 4-node network where greedy 0->1->2->3 (1) would block without backward residual edge
    Graph g;
    for (int i = 0; i < 4; ++i) g.addVertex("N" + std::to_string(i), 0.f, 0.f);
    g.addEdge(0, 1, 1.0, 10.0, true);
    g.addEdge(0, 2, 1.0, 10.0, true);
    g.addEdge(1, 2, 1.0, 1.0, true);
    g.addEdge(1, 3, 1.0, 10.0, true);
    g.addEdge(2, 3, 1.0, 10.0, true);

    MaxFlowResult res = edmondsKarp(g, 0, 3);
    EXPECT_DOUBLE_EQ(res.maxFlowValue, 20.0);

    double minCutSum = 0.0;
    for (const Edge& e : res.minCutEdges) {
        minCutSum += e.capacity;
    }
    EXPECT_DOUBLE_EQ(res.maxFlowValue, minCutSum) << "Max-flow must equal summed min-cut capacity!";
}

// =============================================================================
// Validator Wiring for Adnan's 5 Missions (3.2, 4.1, 4.2, 5.1, 5.2)
// =============================================================================

TEST(EscapeNetworkValidatorTest, ValidatesAllFiveAdnanMissions) {
    Validator validator;
    LevelMetadata meta;
    std::string err;

    // 3.2: Prim MST
    {
        Graph g;
        ASSERT_TRUE(Level3_2::loadPredefinedGraph(g, meta, err)) << err;
        PowerGridReport rep = Level3_2::computePowerGrid(g, 0);
        validator.configure(Level3_2::LEVEL_ID, 0);
        std::vector<int> eIds;
        for (const Edge& e : rep.mstEdges) {
            EXPECT_TRUE(validator.validateStep(g, e.id).valid);
            eIds.push_back(e.id);
        }
        EXPECT_TRUE(validator.validateSubmission(g, eIds).valid);
    }

    // 4.1: Kahn Topological Sort
    {
        Graph g;
        ASSERT_TRUE(Level4_1::loadPredefinedGraph(g, meta, err)) << err;
        HeistScheduleReport rep = Level4_1::computeSchedule(g);
        validator.configure(Level4_1::LEVEL_ID);
        for (int v : rep.order) {
            EXPECT_TRUE(validator.validateStep(g, v).valid);
        }
        EXPECT_TRUE(validator.validateSubmission(g, rep.order).valid);
    }

    // 4.2: Bipartite Crew Assignment
    {
        Graph g;
        ASSERT_TRUE(Level4_2::loadPredefinedGraph(g, meta, err)) << err;
        CrewAssignmentReport rep = Level4_2::checkCrewAssignment(g);
        validator.configure(Level4_2::LEVEL_ID);
        EXPECT_TRUE(validator.validateStep(g, 0).valid);
        EXPECT_TRUE(validator.validateSubmission(g, rep.color).valid);
    }

    // 5.1: Bridges & Articulation Points
    {
        Graph g;
        ASSERT_TRUE(Level5_1::loadPredefinedGraph(g, meta, err)) << err;
        WeakPointReport rep = Level5_1::analyzeWeakPoints(g);
        validator.configure(Level5_1::LEVEL_ID);
        std::vector<int> bIds, apIds;
        for (const Edge& e : rep.bridges) {
            bIds.push_back(e.id);
            EXPECT_TRUE(validator.validateStep(g, e.id).valid);
        }
        for (int ap : rep.articulationPoints) {
            apIds.push_back(ap);
            EXPECT_TRUE(validator.validateStep(g, ap).valid);
        }
        EXPECT_TRUE(validator.validateWeakPoints(g, bIds, apIds).valid);

        std::vector<int> packed;
        packed.push_back(static_cast<int>(bIds.size()));
        packed.insert(packed.end(), bIds.begin(), bIds.end());
        packed.insert(packed.end(), apIds.begin(), apIds.end());
        EXPECT_TRUE(validator.validateSubmission(g, packed).valid);
    }

    // 5.2: Edmonds-Karp Max Flow
    {
        Graph g;
        ASSERT_TRUE(Level5_2::loadPredefinedGraph(g, meta, err)) << err;
        EscapeCapacityReport rep = Level5_2::computeEscapeCapacity(g, 0, 5);
        validator.configure(Level5_2::LEVEL_ID, 0, 5);
        std::vector<int> cutIds;
        for (const Edge& e : rep.minCutEdges) cutIds.push_back(e.id);
        EXPECT_TRUE(validator.validateMaxFlow(g, rep.maxFlowValue, cutIds).valid);

        std::vector<int> sub;
        sub.push_back(static_cast<int>(rep.maxFlowValue));
        sub.insert(sub.end(), cutIds.begin(), cutIds.end());
        EXPECT_TRUE(validator.validateSubmission(g, sub).valid);
    }
}

// =============================================================================
// Deliverable 2 SaveManager Persistence & Wrong-Selection Rejection Audits
// =============================================================================

TEST(EscapeNetworkSaveManagerTest, SaveLoadRoundTripAndCorruptFileHandling) {
    const std::string testPath = "test_escape_network_save.dat";
    std::remove(testPath.c_str());

    EscapeSaveData out;
    out.completed[0] = true;  out.stars[0] = 3;
    out.completed[2] = true;  out.stars[2] = 2;
    out.completed[9] = true;  out.stars[9] = 5; // Should clamp to 3
    out.completed[4] = false; out.stars[4] = -2; // Should clamp to 0

    ASSERT_TRUE(SaveManager::saveToFile(testPath, out));

    EscapeSaveData loaded;
    ASSERT_TRUE(SaveManager::loadFromFile(testPath, loaded));
    EXPECT_TRUE(loaded.completed[0]);
    EXPECT_EQ(loaded.stars[0], 3);
    EXPECT_FALSE(loaded.completed[1]);
    EXPECT_EQ(loaded.stars[1], 0);
    EXPECT_TRUE(loaded.completed[2]);
    EXPECT_EQ(loaded.stars[2], 2);
    EXPECT_FALSE(loaded.completed[4]);
    EXPECT_EQ(loaded.stars[4], 0);
    EXPECT_TRUE(loaded.completed[9]);
    EXPECT_EQ(loaded.stars[9], 3);

    // Reject missing file
    EscapeSaveData missing;
    EXPECT_FALSE(SaveManager::loadFromFile("nonexistent_escape_save_999.dat", missing));

    // Reject wrong header (must not parse D1 savegame.dat format)
    {
        std::ofstream bad(testPath, std::ios::trunc);
        bad << "VAULT_HEIST_SAVE_V1\nCOMPLETED 1 1 1 1 1 1 1 1 1 1\n";
    }
    EscapeSaveData badLoaded;
    EXPECT_FALSE(SaveManager::loadFromFile(testPath, badLoaded));

    std::remove(testPath.c_str());
}

TEST(EscapeNetworkValidatorTest, RejectsWrongVertexAndEdgeSelectionsAcrossMissions) {
    LevelManager lm;
    Validator validator;
    LevelMetadata meta;
    std::string err;

    // 1.1: Wrong neighbor list / wrong summary must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(11, g, meta, err)) << err;
        validator.configure(11, 0);
        EXPECT_FALSE(validator.validateSubmission(g, {3, 4}).valid);
        validator.configure(11);
        EXPECT_FALSE(validator.validateSubmission(g, {1, 0, 0, 0}).valid);
    }

    // 1.2: Clicking wrong starting vertex must be rejected in both step & submission
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(12, g, meta, err)) << err;
        validator.configure(Level1_2::LEVEL_ID, 0, -1, Validator::MODE_BFS);
        EXPECT_FALSE(validator.validateStep(g, 3).valid);
        EXPECT_FALSE(validator.validateSubmission(g, {3, 0, 1, 2, 4, 5}).valid);
    }

    // 2.1: Clicking wrong vertex / suboptimal route must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(21, g, meta, err)) << err;
        validator.configure(Level2_1::LEVEL_ID, 0, 5);
        EXPECT_FALSE(validator.validateStep(g, 4).valid);
        EXPECT_FALSE(validator.validateSubmission(g, {0, 4, 5}).valid);
    }

    // 2.2: Clicking wrong toll route vertex must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(22, g, meta, err)) << err;
        validator.configure(Level2_2::LEVEL_ID, 0, 4);
        EXPECT_FALSE(validator.validateStep(g, 3).valid);
        EXPECT_FALSE(validator.validateSubmission(g, {0, 4}).valid);
    }

    // 3.1 & 3.2: Selecting wrong edge / incomplete MST must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(31, g, meta, err)) << err;
        validator.configure(Level3_1::LEVEL_ID);
        EXPECT_FALSE(validator.validateSubmission(g, {0}).valid);
    }
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(32, g, meta, err)) << err;
        validator.configure(Level3_2::LEVEL_ID, 0);
        EXPECT_FALSE(validator.validateSubmission(g, {0}).valid);
    }

    // 4.1: Out-of-order topological vertex selection must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(41, g, meta, err)) << err;
        validator.configure(Level4_1::LEVEL_ID);
        EXPECT_FALSE(validator.validateStep(g, 5).valid);
        EXPECT_FALSE(validator.validateSubmission(g, {5, 4, 3, 2, 1, 0}).valid);
    }

    // 4.2: Monochromatic vertex coloring must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(42, g, meta, err)) << err;
        validator.configure(Level4_2::LEVEL_ID);
        EXPECT_FALSE(validator.validateSubmission(g, {0, 0, 0, 0, 0, 0}).valid);
    }

    // 5.1: Wrong articulation point / bridge set must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(51, g, meta, err)) << err;
        validator.configure(Level5_1::LEVEL_ID);
        EXPECT_FALSE(validator.validateSubmission(g, {0, 0}).valid); // 0 bridges, vertex 0 (not AP)
    }

    // 5.2: Wrong max-flow / min-cut submission must be rejected
    {
        Graph g;
        ASSERT_TRUE(lm.loadLevelById(52, g, meta, err)) << err;
        validator.configure(Level5_2::LEVEL_ID, 0, 5);
        EXPECT_FALSE(validator.validateMaxFlow(g, 999.0, {0}).valid);
    }
}

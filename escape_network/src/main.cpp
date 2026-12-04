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
#include "Renderer.h"
#include "ScoreManager.h"
#include "StatePanel.h"
#include "Validator.h"
#include <SFML/Graphics.hpp>
#include <cmath>
#include <iostream>
#include <optional>
#include <string>

using namespace EscapeNetwork;

namespace {

// Screen state constants (no enum / enum class allowed)
static const int SCREEN_MAIN_MENU    = 0;
static const int SCREEN_INSTRUCTIONS = 1;
static const int SCREEN_CAMPAIGN_MAP = 2;
static const int SCREEN_LEVEL_PLAY   = 3;
static const int SCREEN_RESULT       = 4;

struct CampaignEntry {
    int levelId;
    int act;
    const char* title;
    const char* conceptText;
    bool completed;
    int stars;
};

// Fixed-capacity algorithm step snapshot for UI playback (no std::vector)
struct SimStep {
    static const int MAX_V = 32;
    static const int MAX_E = 64;
    int vStates[MAX_V];
    int eStates[MAX_E];
    double eFlow[MAX_E];
    int currentVertex;
    std::string label;
    std::string detail;

    SimStep() : currentVertex(-1) {
        for (int i = 0; i < MAX_V; ++i) vStates[i] = VS_UNVISITED;
        for (int i = 0; i < MAX_E; ++i) {
            eStates[i] = VS_UNVISITED;
            eFlow[i] = 0.0;
        }
    }
};

struct MissionSimulation {
    static const int MAX_STEPS = 64;
    SimStep steps[MAX_STEPS];
    int stepCount;
    int currentStep;
    std::string algorithmName;
    std::string referenceSummary;
    std::string explanation;
    bool validOutcome;
    int earnedStars;
    int heatCapacity;
    bool isRouteMission;

    MissionSimulation()
        : stepCount(0), currentStep(0), validOutcome(false),
          earnedStars(0), heatCapacity(0), isRouteMission(false) {}

    void reset() {
        for (int i = 0; i < MAX_STEPS; ++i) {
            steps[i] = SimStep();
        }
        stepCount = 0;
        currentStep = 0;
        algorithmName = "";
        referenceSummary = "";
        explanation = "";
        validOutcome = false;
        earnedStars = 0;
        heatCapacity = 0;
        isRouteMission = false;
    }
};

bool loadFontWithFallback(sf::Font& font) {
    const char* candidates[] = {
        "assets/fonts/arial.ttf",
        "../assets/fonts/arial.ttf",
        "../../assets/fonts/arial.ttf",
        "../../../assets/fonts/arial.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/segoeui.ttf"
    };
    for (const char* path : candidates) {
        if (font.openFromFile(path)) return true;
    }
    return false;
}

std::string joinInts(const int* arr, int count, const char* sep = " -> ") {
    std::string s;
    for (int i = 0; i < count; ++i) {
        if (i > 0) s += sep;
        s += std::to_string(arr[i]);
    }
    return s;
}

int findEdgeBetween(const Graph& g, int u, int v) {
    const int eCount = g.getEdgeCount();
    int best = -1;
    double bestW = 0.0;
    for (int i = 0; i < eCount; ++i) {
        const Edge* e = g.getEdge(i);
        if (!e) continue;
        bool match = (e->from == u && e->to == v) || (!e->directed && e->from == v && e->to == u);
        if (match && (best < 0 || e->weight < bestW)) {
            best = i;
            bestW = e->weight;
        }
    }
    return best;
}

void buildMissionSimulation(int levelId,
                            const Graph& graph,
                            const Validator& validator,
                            ScoreManager& scoreManager,
                            MissionSimulation& sim,
                            bool level12UseDfs = false) {
    sim.reset();
    const int n = graph.getVertexCount();
    const int m = graph.getEdgeCount();
    auto clampV = [&](int x) { return (x < SimStep::MAX_V) ? x : SimStep::MAX_V; };
    auto clampE = [&](int x) { return (x < SimStep::MAX_E) ? x : SimStep::MAX_E; };
    const int vn = clampV(n);
    const int en = clampE(m);

    if (levelId == 11) {
        sim.algorithmName = "Graph Representation";
        GraphSummary gs = Level1_1::getSummary(graph);
        for (int i = 0; i < vn && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            SimStep& st = sim.steps[sim.stepCount++];
            for (int k = 0; k < i; ++k) st.vStates[k] = VS_VISITED;
            st.vStates[i] = VS_CURRENT;
            st.currentVertex = i;
            const auto& nbrs = graph.getNeighbors(i);
            st.label = "Inspect vertex " + std::to_string(i) + " (deg=" + std::to_string(nbrs.size()) + ")";
            st.detail = "Adjacency row [" + std::to_string(i) + "] -> " + std::to_string(nbrs.size()) + " neighbors";
        }
        if (sim.stepCount < MissionSimulation::MAX_STEPS) {
            SimStep& fin = sim.steps[sim.stepCount++];
            for (int k = 0; k < vn; ++k) fin.vStates[k] = VS_ACCEPTED;
            fin.label = "Inspection complete";
            fin.detail = "V=" + std::to_string(gs.vertexCount) + ", E=" + std::to_string(gs.edgeCount);
        }
        sim.validOutcome = true;
        sim.earnedStars = scoreManager.calculateNonRouteStars(true, 2);
        sim.referenceSummary = "V=" + std::to_string(gs.vertexCount) + ", E=" + std::to_string(gs.edgeCount) +
                               (gs.connected ? ", Connected" : ", Disconnected") +
                               (gs.hasCycle ? ", Cyclic" : ", Acyclic");
        sim.explanation = "Adjacency list matches all vertex degrees and incident edges.";
    }
    else if (levelId == 12) {
        sim.algorithmName = level12UseDfs ? "DFS + Components + Cycle" : "BFS + Components + Cycle";
        std::vector<TraversalStep> tSteps;
        std::vector<int> order = level12UseDfs
            ? Level1_2::runDfs(graph, Level1_2::DEFAULT_START_VERTEX, tSteps)
            : Level1_2::runBfs(graph, Level1_2::DEFAULT_START_VERTEX, tSteps);
        ScoutReport rep = Level1_2::scout(graph, Level1_2::DEFAULT_START_VERTEX);

        for (std::size_t s = 0; s < tSteps.size() && sim.stepCount < MissionSimulation::MAX_STEPS; ++s) {
            SimStep& st = sim.steps[sim.stepCount++];
            for (std::size_t j = 0; j < tSteps[s].visitedVertexIds.size(); ++j) {
                int vid = tSteps[s].visitedVertexIds[j];
                if (vid >= 0 && vid < vn) st.vStates[vid] = VS_VISITED;
            }
            for (std::size_t j = 0; j < tSteps[s].frontierVertexIds.size(); ++j) {
                int vid = tSteps[s].frontierVertexIds[j];
                if (vid >= 0 && vid < vn && st.vStates[vid] == VS_UNVISITED) st.vStates[vid] = VS_FRONTIER;
            }
            if (tSteps[s].currentVertexId >= 0 && tSteps[s].currentVertexId < vn) {
                st.vStates[tSteps[s].currentVertexId] = VS_CURRENT;
            }
            st.currentVertex = tSteps[s].currentVertexId;
            st.label = tSteps[s].label;
            st.detail = std::string(level12UseDfs ? "Stack size: " : "Queue size: ") +
                        std::to_string(tSteps[s].frontierVertexIds.size()) +
                        " | Components: " + std::to_string(rep.componentCount) +
                        " | Cycle: " + (rep.hasCycle ? "YES" : "NO");
        }
        int* ordArr = order.empty() ? nullptr : &order[0];
        ValidationResult vr = validator.validateTraversal(graph, ordArr, static_cast<int>(order.size()), Level1_2::DEFAULT_START_VERTEX);
        sim.validOutcome = vr.valid;
        sim.earnedStars = scoreManager.calculateNonRouteStars(vr.valid, 2);
        sim.referenceSummary = std::string(level12UseDfs ? "DFS from 0: " : "BFS from 0: ") +
                               joinInts(ordArr, static_cast<int>(order.size())) +
                               " | Components=" + std::to_string(rep.componentCount) +
                               " | Cycle=" + (rep.hasCycle ? "YES" : "NO");
        sim.explanation = vr.message;
    }
    else if (levelId == 21) {
        sim.algorithmName = "Dijkstra (Binary Heap)";
        sim.isRouteMission = true;
        EscapeRouteReport rep = Level2_1::computeFastestEscape(graph, Level2_1::DEFAULT_SOURCE_VERTEX, Level2_1::DEFAULT_TARGET_VERTEX);
        sim.heatCapacity = ScoreManager::computeRouteHeatCapacity(rep.shortestDistance);

        for (std::size_t i = 0; i < rep.path.size() && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            SimStep& st = sim.steps[sim.stepCount++];
            for (std::size_t k = 0; k <= i; ++k) {
                int vid = rep.path[k];
                if (vid >= 0 && vid < vn) st.vStates[vid] = (k == i) ? VS_CURRENT : VS_ACCEPTED;
                if (k > 0) {
                    int eid = findEdgeBetween(graph, rep.path[k - 1], rep.path[k]);
                    if (eid >= 0 && eid < en) st.eStates[eid] = VS_ACCEPTED;
                }
            }
            st.currentVertex = rep.path[i];
            st.label = "Settle shortest-path vertex " + std::to_string(rep.path[i]);
            st.detail = "Optimal Cost: " + std::to_string(static_cast<int>(std::round(rep.shortestDistance))) +
                        " | Heat Budget: " + std::to_string(sim.heatCapacity);
        }
        int* pArr = rep.path.empty() ? nullptr : &rep.path[0];
        ValidationResult vr = validator.validateShortestPath(
            graph, pArr, static_cast<int>(rep.path.size()),
            rep.shortestDistance, Level2_1::DEFAULT_SOURCE_VERTEX, Level2_1::DEFAULT_TARGET_VERTEX);
        sim.validOutcome = vr.valid && !rep.rejectedNegativeWeight && rep.reachable;
        sim.earnedStars = scoreManager.calculateRouteStars(
            rep.shortestDistance, rep.shortestDistance,
            static_cast<int>(std::round(rep.shortestDistance)) + scoreManager.getHeatUsed(),
            sim.heatCapacity, sim.validOutcome);
        sim.referenceSummary = "Path: " + joinInts(pArr, static_cast<int>(rep.path.size())) +
                               " (Cost = " + std::to_string(static_cast<int>(std::round(rep.shortestDistance))) + ")";
        sim.explanation = vr.message;
    }
    else if (levelId == 22) {
        sim.algorithmName = "Bellman-Ford (Neg. Weights)";
        sim.isRouteMission = true;
        TollRouteReport rep = Level2_2::computeTollRoute(graph, Level2_2::DEFAULT_SOURCE_VERTEX, Level2_2::DEFAULT_TARGET_VERTEX);
        sim.heatCapacity = ScoreManager::computeRouteHeatCapacity(rep.shortestDistance);
        for (std::size_t i = 0; i < rep.path.size() && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            SimStep& st = sim.steps[sim.stepCount++];
            for (std::size_t k = 0; k <= i; ++k) {
                int vid = rep.path[k];
                if (vid >= 0 && vid < vn) st.vStates[vid] = (k == i) ? VS_CURRENT : VS_ACCEPTED;
                if (k > 0) {
                    int eid = findEdgeBetween(graph, rep.path[k - 1], rep.path[k]);
                    if (eid >= 0 && eid < en) st.eStates[eid] = VS_ACCEPTED;
                }
            }
            st.currentVertex = rep.path[i];
            st.label = "Relax along toll route -> vertex " + std::to_string(rep.path[i]);
            st.detail = "Neg Cycle: " + std::string(rep.hasNegativeCycleReachableFromSource ? "DETECTED" : "NONE") +
                        " | Dist: " + std::to_string(static_cast<int>(std::round(rep.shortestDistance))) +
                        " | Heat: " + std::to_string(sim.heatCapacity);
        }
        int* pArr = rep.path.empty() ? nullptr : &rep.path[0];
        ValidationResult vr = validator.validateShortestPath(
            graph, pArr, static_cast<int>(rep.path.size()),
            rep.shortestDistance, Level2_2::DEFAULT_SOURCE_VERTEX, Level2_2::DEFAULT_TARGET_VERTEX);
        sim.validOutcome = vr.valid && !rep.hasNegativeCycleReachableFromSource && rep.reachable;
        int routeHeat = static_cast<int>(std::round(rep.shortestDistance));
        if (routeHeat < 0) routeHeat = 0;
        routeHeat += scoreManager.getHeatUsed();
        sim.earnedStars = scoreManager.calculateRouteStars(
            rep.shortestDistance, rep.shortestDistance,
            routeHeat, sim.heatCapacity, sim.validOutcome);
        sim.referenceSummary = "Path: " + joinInts(pArr, static_cast<int>(rep.path.size())) +
                               " (Net Cost = " + std::to_string(static_cast<int>(std::round(rep.shortestDistance))) + ")";
        sim.explanation = vr.message + " (V-1 passes + negative-cycle check).";
    }
    else if (levelId == 31 || levelId == 32) {
        bool isPrim = (levelId == 32);
        sim.algorithmName = isPrim ? "Prim's MST (Binary Heap)" : "Kruskal + Union-Find MST";
        double totalW = 0.0;
        int edgeIds[SimStep::MAX_E];
        int eLen = 0;

        if (isPrim) {
            PowerGridReport rep = Level3_2::computePowerGrid(graph, Level3_2::DEFAULT_START_VERTEX);
            totalW = rep.totalWeight;
            for (std::size_t i = 0; i < rep.mstEdges.size() && eLen < SimStep::MAX_E; ++i) {
                edgeIds[eLen++] = rep.mstEdges[i].id;
            }
        } else {
            TunnelPlanReport rep = Level3_1::computeTunnelPlan(graph);
            totalW = rep.totalWeight;
            for (std::size_t i = 0; i < rep.mstEdges.size() && eLen < SimStep::MAX_E; ++i) {
                edgeIds[eLen++] = rep.mstEdges[i].id;
            }
        }

        double runningW = 0.0;
        for (int i = 0; i < eLen && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            SimStep& st = sim.steps[sim.stepCount++];
            runningW = 0.0;
            for (int k = 0; k <= i; ++k) {
                const Edge* ep = graph.getEdge(edgeIds[k]);
                if (!ep) continue;
                runningW += ep->weight;
                if (edgeIds[k] >= 0 && edgeIds[k] < en) st.eStates[edgeIds[k]] = (k == i) ? VS_CURRENT : VS_ACCEPTED;
                if (ep->from >= 0 && ep->from < vn) st.vStates[ep->from] = VS_ACCEPTED;
                if (ep->to >= 0 && ep->to < vn) st.vStates[ep->to] = VS_ACCEPTED;
            }
            const Edge* curE = graph.getEdge(edgeIds[i]);
            st.label = curE
                ? ("Accept edge (" + std::to_string(curE->from) + ", " + std::to_string(curE->to) + ") w=" + std::to_string(static_cast<int>(curE->weight)))
                : "Accept MST edge";
            st.detail = "MST Edges: " + std::to_string(i + 1) + " / " + std::to_string(n - 1) +
                        " | Weight: " + std::to_string(static_cast<int>(std::round(runningW)));
        }

        ValidationResult vr = validator.validateMST(graph, edgeIds, eLen, totalW);
        sim.validOutcome = vr.valid;
        sim.earnedStars = scoreManager.calculateNonRouteStars(vr.valid, 2);
        sim.referenceSummary = "MST Weight = " + std::to_string(static_cast<int>(std::round(totalW))) +
                               " using " + std::to_string(eLen) + " edges (V-1)";
        sim.explanation = vr.message;
    }
    else if (levelId == 41) {
        sim.algorithmName = "Kahn's Topological Sort";
        HeistScheduleReport rep = Level4_1::computeSchedule(graph);
        int* ordArr = rep.order.empty() ? nullptr : &rep.order[0];
        int ordLen = static_cast<int>(rep.order.size());

        for (int i = 0; i < ordLen && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            SimStep& st = sim.steps[sim.stepCount++];
            for (int k = 0; k <= i; ++k) {
                int vid = ordArr[k];
                if (vid >= 0 && vid < vn) st.vStates[vid] = (k == i) ? VS_CURRENT : VS_ACCEPTED;
            }
            st.currentVertex = ordArr[i];
            st.label = "Peel zero-in-degree task: vertex " + std::to_string(ordArr[i]);
            st.detail = "Order so far: " + joinInts(ordArr, i + 1);
        }

        ValidationResult vr = validator.validateTopologicalOrder(graph, ordArr, ordLen);
        sim.validOutcome = !rep.hasCycle && vr.valid;
        sim.earnedStars = scoreManager.calculateNonRouteStars(sim.validOutcome, 2);
        sim.referenceSummary = rep.hasCycle
            ? "Cycle detected: topological ordering impossible"
            : ("Order: " + joinInts(ordArr, ordLen));
        sim.explanation = vr.message;
    }
    else if (levelId == 42) {
        sim.algorithmName = "Bipartite BFS Two-Colouring";
        CrewAssignmentReport rep = Level4_2::checkCrewAssignment(graph);
        int colCount = static_cast<int>(rep.color.size());

        for (int i = 0; i < colCount && i < vn && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            SimStep& st = sim.steps[sim.stepCount++];
            for (int k = 0; k <= i; ++k) {
                if (rep.color[k] == 0) st.vStates[k] = VS_FRONTIER;      // Team A (Blue)
                else if (rep.color[k] == 1) st.vStates[k] = VS_ACCEPTED; // Team B (Green)
            }
            st.vStates[i] = VS_CURRENT;
            st.currentVertex = i;
            st.label = "Assign vertex " + std::to_string(i) + " -> " +
                       (rep.color[i] == 0 ? "Team A (Blue)" : "Team B (Green)");
            st.detail = "Bipartite: " + std::string(rep.isBipartite ? "YES" : "CONFLICT");
        }
        if (sim.stepCount < MissionSimulation::MAX_STEPS) {
            SimStep& fin = sim.steps[sim.stepCount++];
            for (int k = 0; k < colCount && k < vn; ++k) {
                fin.vStates[k] = (rep.color[k] == 0) ? VS_FRONTIER : VS_ACCEPTED;
            }
            fin.label = rep.isBipartite ? "Valid 2-colouring found" : "Odd-cycle conflict detected";
            fin.detail = rep.isBipartite ? "No monochromatic edges" : "Same-colour edge found";
        }

        const int* colPtr = rep.color.empty() ? nullptr : &rep.color[0];
        ValidationResult vr = validator.validateBipartite(graph, colPtr, colCount);
        sim.validOutcome = rep.isBipartite && vr.valid;
        sim.earnedStars = scoreManager.calculateNonRouteStars(sim.validOutcome, 2);
        sim.referenceSummary = rep.isBipartite
            ? "Bipartite: 2-colourable into Team A & Team B"
            : "Not bipartite: odd-cycle conflict detected";
        sim.explanation = vr.message;
    }
    else if (levelId == 51) {
        sim.algorithmName = "Bridges & Articulation Points";
        WeakPointReport rep = Level5_1::analyzeWeakPoints(graph);

        std::vector<int> bIds;
        for (std::size_t i = 0; i < rep.bridges.size() && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            bIds.push_back(rep.bridges[i].id);
            SimStep& st = sim.steps[sim.stepCount++];
            for (std::size_t k = 0; k <= i; ++k) {
                const Edge& be = rep.bridges[k];
                if (be.id >= 0 && be.id < en) st.eStates[be.id] = (k == i) ? VS_CURRENT : VS_REJECTED;
            }
            st.label = "Critical bridge edge (" + std::to_string(rep.bridges[i].from) + ", " +
                       std::to_string(rep.bridges[i].to) + ")";
            st.detail = "Bridges found: " + std::to_string(i + 1) + "/" + std::to_string(rep.bridges.size());
        }

        std::vector<int> apIds;
        for (std::size_t i = 0; i < rep.articulationPoints.size() && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            int ap = rep.articulationPoints[i];
            apIds.push_back(ap);
            SimStep& st = sim.steps[sim.stepCount++];
            for (const Edge& be : rep.bridges) {
                if (be.id >= 0 && be.id < en) st.eStates[be.id] = VS_ACCEPTED;
            }
            for (std::size_t k = 0; k <= i; ++k) {
                int v = rep.articulationPoints[k];
                if (v >= 0 && v < vn) st.vStates[v] = (k == i) ? VS_CURRENT : VS_ACCEPTED;
            }
            st.currentVertex = ap;
            st.label = "Articulation point: vertex " + std::to_string(ap);
            st.detail = "Cut vertices: " + std::to_string(i + 1) + "/" + std::to_string(rep.articulationPoints.size());
        }

        ValidationResult vr = validator.validateWeakPoints(graph, bIds, apIds);
        sim.validOutcome = vr.valid;
        sim.earnedStars = scoreManager.calculateNonRouteStars(vr.valid, 2);
        sim.referenceSummary = "Bridges: " + std::to_string(bIds.size()) +
                               " | Articulation Points: " +
                               (apIds.empty() ? "None" : joinInts(&apIds[0], static_cast<int>(apIds.size()), ", "));
        sim.explanation = vr.message;
    }
    else if (levelId == 52) {
        sim.algorithmName = "Edmonds-Karp Max Flow";
        EscapeCapacityReport rep = Level5_2::computeEscapeCapacity(
            graph, Level5_2::DEFAULT_SOURCE_VERTEX, Level5_2::DEFAULT_TARGET_VERTEX);

        std::vector<int> cutIds;
        for (std::size_t i = 0; i < rep.minCutEdges.size() && sim.stepCount < MissionSimulation::MAX_STEPS; ++i) {
            cutIds.push_back(rep.minCutEdges[i].id);
            SimStep& st = sim.steps[sim.stepCount++];
            for (int v = 0; v < vn; ++v) st.vStates[v] = VS_VISITED;
            st.vStates[Level5_2::DEFAULT_SOURCE_VERTEX] = VS_ACCEPTED;
            st.vStates[Level5_2::DEFAULT_TARGET_VERTEX] = VS_ACCEPTED;
            for (std::size_t k = 0; k <= i; ++k) {
                int eid = rep.minCutEdges[k].id;
                if (eid >= 0 && eid < en) {
                    st.eStates[eid] = (k == i) ? VS_CURRENT : VS_REJECTED;
                    st.eFlow[eid] = rep.minCutEdges[k].capacity;
                }
            }
            st.label = "Min-cut saturated edge (" + std::to_string(rep.minCutEdges[i].from) + " -> " +
                       std::to_string(rep.minCutEdges[i].to) + ") cap=" +
                       std::to_string(static_cast<int>(std::round(rep.minCutEdges[i].capacity)));
            st.detail = "Max Flow = " + std::to_string(static_cast<int>(std::round(rep.maxFlowValue)));
        }

        ValidationResult vr = validator.validateMaxFlow(graph, rep.maxFlowValue, cutIds);
        sim.validOutcome = vr.valid;
        sim.earnedStars = scoreManager.calculateNonRouteStars(vr.valid, 2);
        sim.referenceSummary = "Max Flow = " + std::to_string(static_cast<int>(std::round(rep.maxFlowValue))) +
                               " (Min-Cut edges: " + std::to_string(cutIds.size()) + ")";
        sim.explanation = vr.message;
    }
}

void applySimStepToVisuals(const MissionSimulation& sim, int stepIdx, GraphVisuals& visuals) {
    if (stepIdx < 0 || stepIdx >= sim.stepCount) return;
    const SimStep& st = sim.steps[stepIdx];
    for (int i = 0; i < visuals.vertexCount && i < SimStep::MAX_V; ++i) {
        visuals.vertexStates[i] = st.vStates[i];
    }
    for (int i = 0; i < visuals.edgeCount && i < SimStep::MAX_E; ++i) {
        visuals.edgeStates[i] = st.eStates[i];
        visuals.edgeFlow[i] = st.eFlow[i];
    }
}

} // namespace

int main() {
    constexpr unsigned int WIN_W = 1280;
    constexpr unsigned int WIN_H = 800;

    sf::RenderWindow window(sf::VideoMode({WIN_W, WIN_H}), "Vault Heist: The Escape Network");
    window.setFramerateLimit(60);

    sf::Font font;
    if (!loadFontWithFallback(font)) {
        std::cerr << "Warning: Could not load a UI font; text may not render.\n";
    }

    Renderer renderer;
    LevelManager levelManager;
    ScoreManager scoreManager;
    StatePanel statePanel;
    Validator validator;
    MissionSimulation sim;

    static const int CAMPAIGN_COUNT = 10;
    CampaignEntry campaign[CAMPAIGN_COUNT] = {
        { 11, 1, "1.1 Map the City",        "Representations & Degrees",     false, 0 },
        { 12, 1, "1.2 Scout the Districts", "BFS, DFS, Components & Cycles", false, 0 },
        { 21, 2, "2.1 Fastest Escape",      "Dijkstra (Binary Heap)",        false, 0 },
        { 22, 2, "2.2 Toll Trap",           "Bellman-Ford & Neg. Cycles",    false, 0 },
        { 31, 3, "3.1 Build the Tunnel",    "Kruskal + Union-Find MST",      false, 0 },
        { 32, 3, "3.2 Power the District",  "Prim's MST (Binary Heap)",      false, 0 },
        { 41, 4, "4.1 Schedule the Heist",  "Kahn's Topological Sort",       false, 0 },
        { 42, 4, "4.2 Crew Assignment",     "Bipartite BFS Two-Colouring",   false, 0 },
        { 51, 5, "5.1 Find the Weak Point", "Bridges & Articulation Points", false, 0 },
        { 52, 5, "5.2 Escape Capacity",     "Edmonds-Karp Max Flow",         false, 0 }
    };

    int currentScreen = SCREEN_MAIN_MENU;
    int activeCampaignIdx = -1;
    Graph activeGraph;
    LevelMetadata activeMeta;
    GraphVisuals activeVisuals;
    int selectedVertexId = -1;
    int hintIdx = 0;
    bool level12DfsMode = false;
    std::string statusText = "Select a mission from the Campaign Map to begin.";

    auto openMission = [&](int idx) {
        if (idx < 0 || idx >= CAMPAIGN_COUNT) return;
        Graph loadedGraph;
        LevelMetadata loadedMeta;
        std::string err;
        if (!levelManager.loadLevelById(campaign[idx].levelId, loadedGraph, loadedMeta, err)) {
            statusText = "Error loading level: " + err;
            return;
        }
        activeCampaignIdx = idx;
        activeGraph = loadedGraph;
        activeMeta = loadedMeta;
        activeVisuals.resizeFor(activeGraph);
        selectedVertexId = -1;
        hintIdx = 0;
        scoreManager.reset();
        validator.reset();
        statePanel.reset();
        buildMissionSimulation(campaign[idx].levelId, activeGraph, validator, scoreManager, sim, level12DfsMode);
        statePanel.setAlgorithm(sim.algorithmName, sim.stepCount);
        statusText = activeMeta.startStatus.empty() ? activeMeta.objective : activeMeta.startStatus;
        currentScreen = SCREEN_LEVEL_PLAY;
    };

    auto stepSimulation = [&]() {
        if (sim.stepCount <= 0) return;
        if (sim.currentStep < sim.stepCount) {
            applySimStepToVisuals(sim, sim.currentStep, activeVisuals);
            statusText = "Step " + std::to_string(sim.currentStep + 1) + "/" +
                         std::to_string(sim.stepCount) + ": " + sim.steps[sim.currentStep].label;
            sim.currentStep++;
        } else {
            if (activeCampaignIdx >= 0 && activeCampaignIdx < CAMPAIGN_COUNT) {
                campaign[activeCampaignIdx].completed = sim.validOutcome;
                if (sim.earnedStars > campaign[activeCampaignIdx].stars) {
                    campaign[activeCampaignIdx].stars = sim.earnedStars;
                }
            }
            currentScreen = SCREEN_RESULT;
        }
    };

    auto runToCompletion = [&]() {
        if (sim.stepCount > 0) {
            sim.currentStep = sim.stepCount;
            applySimStepToVisuals(sim, sim.stepCount - 1, activeVisuals);
        }
        if (activeCampaignIdx >= 0 && activeCampaignIdx < CAMPAIGN_COUNT) {
            campaign[activeCampaignIdx].completed = sim.validOutcome;
            if (sim.earnedStars > campaign[activeCampaignIdx].stars) {
                campaign[activeCampaignIdx].stars = sim.earnedStars;
            }
        }
        currentScreen = SCREEN_RESULT;
    };

    while (window.isOpen()) {
        sf::Vector2i mp = sf::Mouse::getPosition(window);
        float mx = static_cast<float>(mp.x);
        float my = static_cast<float>(mp.y);

        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            }

            if (const auto* kp = event->getIf<sf::Event::KeyPressed>()) {
                if (kp->code == sf::Keyboard::Key::Escape) {
                    if (currentScreen == SCREEN_LEVEL_PLAY || currentScreen == SCREEN_RESULT) {
                        currentScreen = SCREEN_CAMPAIGN_MAP;
                    } else if (currentScreen == SCREEN_CAMPAIGN_MAP || currentScreen == SCREEN_INSTRUCTIONS) {
                        currentScreen = SCREEN_MAIN_MENU;
                    } else {
                        window.close();
                    }
                } else if (currentScreen == SCREEN_LEVEL_PLAY) {
                    if (kp->code == sf::Keyboard::Key::R) runToCompletion();
                    else if (kp->code == sf::Keyboard::Key::Space || kp->code == sf::Keyboard::Key::S) stepSimulation();
                    else if (kp->code == sf::Keyboard::Key::Backspace) openMission(activeCampaignIdx);
                    else if (kp->code == sf::Keyboard::Key::T && activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == 12) {
                        level12DfsMode = !level12DfsMode;
                        openMission(activeCampaignIdx);
                    } else if (kp->code == sf::Keyboard::Key::H && !activeMeta.hints.empty()) {
                        statusText = "Hint: " + activeMeta.hints[hintIdx % activeMeta.hints.size()];
                        hintIdx++;
                    }
                } else if (currentScreen == SCREEN_RESULT) {
                    if (kp->code == sf::Keyboard::Key::R) openMission(activeCampaignIdx);
                }
            }

            if (const auto* mc = event->getIf<sf::Event::MouseButtonPressed>()) {
                if (mc->button != sf::Mouse::Button::Left) continue;
                float cx = static_cast<float>(mc->position.x);
                float cy = static_cast<float>(mc->position.y);

                if (currentScreen == SCREEN_MAIN_MENU) {
                    float bx = WIN_W * 0.5f - 180.f;
                    if (Renderer::isInside(cx, cy, bx, 310.f, 360.f, 54.f)) {
                        currentScreen = SCREEN_CAMPAIGN_MAP;
                    } else if (Renderer::isInside(cx, cy, bx, 384.f, 360.f, 54.f)) {
                        currentScreen = SCREEN_INSTRUCTIONS;
                    } else if (Renderer::isInside(cx, cy, bx, 458.f, 360.f, 54.f)) {
                        window.close();
                    }
                } else if (currentScreen == SCREEN_INSTRUCTIONS) {
                    if (Renderer::isInside(cx, cy, WIN_W * 0.5f - 120.f, 680.f, 240.f, 48.f)) {
                        currentScreen = SCREEN_MAIN_MENU;
                    }
                } else if (currentScreen == SCREEN_CAMPAIGN_MAP) {
                    if (Renderer::isInside(cx, cy, 1050.f, 28.f, 190.f, 40.f)) {
                        currentScreen = SCREEN_MAIN_MENU;
                    }
                    for (int i = 0; i < CAMPAIGN_COUNT; ++i) {
                        int actIdx = i / 2;
                        int colIdx = i % 2;
                        float rowY = 120.f + static_cast<float>(actIdx) * 124.f;
                        float cardX = (colIdx == 0) ? 50.f : 655.f;
                        if (Renderer::isInside(cx, cy, cardX, rowY + 34.f, 575.f, 66.f)) {
                            openMission(i);
                            break;
                        }
                    }
                } else if (currentScreen == SCREEN_LEVEL_PLAY) {
                    if (Renderer::isInside(cx, cy, 1060.f, 22.f, 185.f, 38.f)) {
                        currentScreen = SCREEN_CAMPAIGN_MAP;
                    } else if (Renderer::isInside(cx, cy, 900.f, 668.f, 105.f, 42.f)) {
                        runToCompletion();
                    } else if (Renderer::isInside(cx, cy, 1018.f, 668.f, 105.f, 42.f)) {
                        stepSimulation();
                    } else if (Renderer::isInside(cx, cy, 1136.f, 668.f, 105.f, 42.f)) {
                        openMission(activeCampaignIdx);
                    } else if (activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == 12 &&
                               Renderer::isInside(cx, cy, 900.f, 718.f, 223.f, 36.f)) {
                        level12DfsMode = !level12DfsMode;
                        openMission(activeCampaignIdx);
                    } else if (Renderer::isInside(cx, cy, 860.f, 22.f, 180.f, 38.f) && !activeMeta.hints.empty()) {
                        statusText = "Hint: " + activeMeta.hints[hintIdx % activeMeta.hints.size()];
                        hintIdx++;
                    } else {
                        int hitV = renderer.hitTestVertex(activeGraph, cx, cy, 40.f, 110.f);
                        if (hitV >= 0) {
                            selectedVertexId = hitV;
                            activeVisuals.resizeFor(activeGraph);
                            if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                                activeVisuals.vertexStates[hitV] = VS_CURRENT;
                            }
                            const Vertex* vPtr = activeGraph.getVertex(hitV);
                            const auto& nbrs = activeGraph.getNeighbors(hitV);
                            statusText = "Inspected [" + std::to_string(hitV) + "] " +
                                         (vPtr ? vPtr->label : "") +
                                         " | Degree/Neighbors: " + std::to_string(nbrs.size());
                        }
                    }
                } else if (currentScreen == SCREEN_RESULT) {
                    if (Renderer::isInside(cx, cy, WIN_W * 0.5f - 230.f, 560.f, 210.f, 50.f)) {
                        openMission(activeCampaignIdx);
                    } else if (Renderer::isInside(cx, cy, WIN_W * 0.5f + 20.f, 560.f, 210.f, 50.f)) {
                        currentScreen = SCREEN_CAMPAIGN_MAP;
                    }
                }
            }
        }

        window.clear(sf::Color(11, 17, 30));

        // =====================================================================
        // 1. MAIN MENU
        // =====================================================================
        if (currentScreen == SCREEN_MAIN_MENU) {
            sf::Text title(font, "VAULT HEIST: THE ESCAPE NETWORK", 38);
            title.setFillColor(sf::Color(245, 195, 55));
            auto tb = title.getLocalBounds();
            title.setOrigin({tb.position.x + tb.size.x * 0.5f, tb.position.y});
            title.setPosition({WIN_W * 0.5f, 120.f});
            window.draw(title);

            sf::Text sub(font, "Deliverable 02 // Graph Algorithms Campaign (5 Acts, 10 Missions)", 18);
            sub.setFillColor(sf::Color(165, 190, 225));
            auto sb = sub.getLocalBounds();
            sub.setOrigin({sb.position.x + sb.size.x * 0.5f, sb.position.y});
            sub.setPosition({WIN_W * 0.5f, 185.f});
            window.draw(sub);

            float bx = WIN_W * 0.5f - 180.f;
            Renderer::drawButton(window, font, "Start Campaign", bx, 310.f, 360.f, 54.f,
                                 Renderer::isInside(mx, my, bx, 310.f, 360.f, 54.f),
                                 sf::Color(28, 72, 118), sf::Color(70, 175, 245), 17);
            Renderer::drawButton(window, font, "Instructions", bx, 384.f, 360.f, 54.f,
                                 Renderer::isInside(mx, my, bx, 384.f, 360.f, 54.f),
                                 sf::Color(30, 48, 76), sf::Color(90, 145, 220), 17);
            Renderer::drawButton(window, font, "Exit", bx, 458.f, 360.f, 54.f,
                                 Renderer::isInside(mx, my, bx, 458.f, 360.f, 54.f),
                                 sf::Color(85, 32, 38), sf::Color(220, 85, 90), 17);

            sf::Text footer(font, "Click an option or press [Esc] to quit", 13);
            footer.setFillColor(sf::Color(125, 145, 175));
            auto fb = footer.getLocalBounds();
            footer.setOrigin({fb.position.x + fb.size.x * 0.5f, fb.position.y});
            footer.setPosition({WIN_W * 0.5f, 560.f});
            window.draw(footer);
        }

        // =====================================================================
        // 2. INSTRUCTIONS
        // =====================================================================
        else if (currentScreen == SCREEN_INSTRUCTIONS) {
            Renderer::drawPanel(window, 140.f, 80.f, 1000.f, 560.f,
                                sf::Color(17, 25, 42), sf::Color(70, 140, 220));
            sf::Text hdr(font, "MISSION BRIEFING & CONTROLS", 26);
            hdr.setFillColor(sf::Color(245, 195, 55));
            hdr.setPosition({180.f, 110.f});
            window.draw(hdr);

            std::string body =
                "1. Navigate 5 Acts (10 missions) from Vault District to the Airfield.\n"
                "2. Click vertices on the graph canvas to inspect degrees and neighbors.\n"
                "3. Use Run [R], Step [Space], Restart [Backspace], and Hint [H] controls.\n"
                "4. Visual Cues: Grey = Unvisited | Gold (*) = Current | Blue (?) = Frontier\n"
                "   Teal (~) = Visited | Green (OK) = Accepted | Red (X) = Rejected.\n"
                "5. Heat & Stars: Minimize mistakes and path cost to earn 3 stars!\n"
                "6. Press [Esc] anytime to return to the previous menu.";
            sf::Text txt(font, body, 16);
            txt.setFillColor(sf::Color(215, 225, 242));
            txt.setPosition({180.f, 180.f});
            txt.setLineSpacing(1.5f);
            window.draw(txt);

            Renderer::drawButton(window, font, "Back to Menu [Esc]", WIN_W * 0.5f - 120.f, 680.f, 240.f, 48.f,
                                 Renderer::isInside(mx, my, WIN_W * 0.5f - 120.f, 680.f, 240.f, 48.f));
        }

        // =====================================================================
        // 3. CAMPAIGN MAP (5 ACTS, 10 MISSIONS)
        // =====================================================================
        else if (currentScreen == SCREEN_CAMPAIGN_MAP) {
            sf::Text hdr(font, "ESCAPE NETWORK // CAMPAIGN MAP (5 ACTS, 10 MISSIONS)", 24);
            hdr.setFillColor(sf::Color(245, 195, 55));
            hdr.setPosition({50.f, 26.f});
            window.draw(hdr);

            Renderer::drawButton(window, font, "Back to Menu [Esc]", 1050.f, 28.f, 190.f, 40.f,
                                 Renderer::isInside(mx, my, 1050.f, 28.f, 190.f, 40.f));

            const char* actTitles[5] = {
                "ACT 1: RECONNAISSANCE (Representations, BFS/DFS, Components, Cycles)",
                "ACT 2: SHORTEST ESCAPE (Dijkstra & Bellman-Ford)",
                "ACT 3: INFRASTRUCTURE MST (Kruskal + Union-Find & Prim)",
                "ACT 4: COORDINATION (Topological Sort & Bipartite Two-Colouring)",
                "ACT 5: BOTTLENECKS & FLOW (Bridges/Articulation & Edmonds-Karp)"
            };

            for (int a = 0; a < 5; ++a) {
                float rowY = 120.f + static_cast<float>(a) * 124.f;
                sf::Text actHdr(font, actTitles[a], 14);
                actHdr.setFillColor(sf::Color(80, 185, 245));
                actHdr.setPosition({50.f, rowY + 6.f});
                window.draw(actHdr);

                for (int c = 0; c < 2; ++c) {
                    int idx = a * 2 + c;
                    const CampaignEntry& entry = campaign[idx];
                    float cardX = (c == 0) ? 50.f : 655.f;
                    bool hov = Renderer::isInside(mx, my, cardX, rowY + 34.f, 575.f, 66.f);

                    std::string badge = entry.completed
                        ? ("[" + std::to_string(entry.stars) + "/3 *]")
                        : "[READY]";
                    std::string label = std::string(entry.title) + "  -  " + entry.conceptText + "   " + badge;

                    Renderer::drawButton(window, font, label, cardX, rowY + 34.f, 575.f, 66.f, hov,
                                         entry.completed ? sf::Color(20, 56, 44) : sf::Color(22, 34, 56),
                                         entry.completed ? sf::Color(75, 215, 130) : sf::Color(70, 130, 200), 14);
                }
            }
        }

        // =====================================================================
        // 4. LEVEL PLAY (Graph Canvas + StatePanel + Run/Step/Restart/Hint)
        // =====================================================================
        else if (currentScreen == SCREEN_LEVEL_PLAY) {
            sf::Text hdr(font, activeMeta.title + "  //  " + activeMeta.conceptText, 18);
            if (hdr.getLocalBounds().size.x > 805.f) {
                hdr.setCharacterSize(15);
            }
            hdr.setFillColor(sf::Color(245, 195, 55));
            hdr.setPosition({40.f, 24.f});
            window.draw(hdr);

            sf::Text obj(font, activeMeta.objective, 13);
            obj.setFillColor(sf::Color(195, 210, 235));
            obj.setPosition({40.f, 54.f});
            window.draw(obj);

            Renderer::drawButton(window, font, "Hint [H]", 860.f, 22.f, 180.f, 38.f,
                                 Renderer::isInside(mx, my, 860.f, 22.f, 180.f, 38.f));
            Renderer::drawButton(window, font, "Campaign Map [Esc]", 1060.f, 22.f, 185.f, 38.f,
                                 Renderer::isInside(mx, my, 1060.f, 22.f, 185.f, 38.f));

            // Graph Canvas Panel
            Renderer::drawPanel(window, 40.f, 110.f, 840.f, 520.f,
                                sf::Color(16, 23, 38), sf::Color(60, 110, 175));
            int hovV = renderer.hitTestVertex(activeGraph, mx, my, 40.f, 110.f);
            renderer.drawGraph(window, font, activeGraph, activeVisuals, 40.f, 110.f, hovV);

            // State Panel (Right)
            Renderer::drawPanel(window, 900.f, 110.f, 345.f, 520.f,
                                sf::Color(18, 26, 44), sf::Color(80, 135, 205));
            sf::Text spHdr(font, "ALGORITHM STATE PANEL", 15);
            spHdr.setFillColor(sf::Color(80, 195, 245));
            spHdr.setPosition({920.f, 128.f});
            window.draw(spHdr);

            std::string stats = "Algorithm: " + sim.algorithmName +
                                "\nStep: " + std::to_string(sim.currentStep) + " / " + std::to_string(sim.stepCount) +
                                "\nVertices (V): " + std::to_string(activeGraph.getVertexCount()) +
                                "   Edges (E): " + std::to_string(activeGraph.getEdgeCount());
            if (sim.isRouteMission) {
                stats += "\nMistakes: " + std::to_string(scoreManager.getMistakeCount()) +
                         "\nHeat Budget: " + std::to_string(sim.heatCapacity);
            }
            if (sim.currentStep > 0 && sim.currentStep <= sim.stepCount) {
                const SimStep& cur = sim.steps[sim.currentStep - 1];
                stats += "\n\n[Current State]\n" + cur.label + "\n" + cur.detail;
            }
            if (selectedVertexId >= 0) {
                stats += "\n\n[Inspected Vertex " + std::to_string(selectedVertexId) + "]\nNeighbors: ";
                const auto& nbrs = activeGraph.getNeighbors(selectedVertexId);
                for (std::size_t i = 0; i < nbrs.size(); ++i) {
                    if (i > 0) stats += ", ";
                    stats += std::to_string(nbrs[i].to);
                }
            }
            sf::Text spTxt(font, stats, 13);
            spTxt.setFillColor(sf::Color(220, 230, 248));
            spTxt.setPosition({920.f, 165.f});
            spTxt.setLineSpacing(1.4f);
            window.draw(spTxt);

            // Bottom Status & Action Controls Bar
            Renderer::drawPanel(window, 40.f, 650.f, 1205.f, 120.f,
                                sf::Color(18, 25, 42), sf::Color(70, 95, 140));
            sf::Text stTxt(font, statusText, 15);
            stTxt.setFillColor(sf::Color(250, 215, 100));
            stTxt.setPosition({62.f, 672.f});
            window.draw(stTxt);

            sf::Text ctTxt(font, "[R] Run  |  [Space/S] Step  |  [Backspace] Restart  |  [H] Hint  |  [Esc] Map", 13);
            ctTxt.setFillColor(sf::Color(165, 185, 215));
            ctTxt.setPosition({62.f, 722.f});
            window.draw(ctTxt);

            Renderer::drawButton(window, font, "Run [R]", 900.f, 668.f, 105.f, 42.f,
                                 Renderer::isInside(mx, my, 900.f, 668.f, 105.f, 42.f),
                                 sf::Color(24, 92, 54), sf::Color(75, 225, 130), 14);
            std::string stepLabel = (sim.stepCount > 0 && sim.currentStep >= sim.stepCount) ? "Submit [S]" : "Step [S]";
            Renderer::drawButton(window, font, stepLabel, 1018.f, 668.f, 105.f, 42.f,
                                 Renderer::isInside(mx, my, 1018.f, 668.f, 105.f, 42.f),
                                 sf::Color(28, 72, 118), sf::Color(80, 175, 250), 14);
            Renderer::drawButton(window, font, "Restart", 1136.f, 668.f, 105.f, 42.f,
                                 Renderer::isInside(mx, my, 1136.f, 668.f, 105.f, 42.f),
                                 sf::Color(85, 40, 42), sf::Color(220, 95, 95), 14);
            if (activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == 12) {
                std::string modeLabel = level12DfsMode ? "Mode: DFS [T]" : "Mode: BFS [T]";
                Renderer::drawButton(window, font, modeLabel, 900.f, 718.f, 223.f, 36.f,
                                     Renderer::isInside(mx, my, 900.f, 718.f, 223.f, 36.f),
                                     sf::Color(35, 52, 84), sf::Color(115, 175, 245), 13);
            }
        }

        // =====================================================================
        // 5. RESULT VIEW (Success/Failure, Stars, Reference Answer, Explanation)
        // =====================================================================
        else if (currentScreen == SCREEN_RESULT) {
            Renderer::drawPanel(window, 220.f, 110.f, 840.f, 540.f,
                                sf::Color(16, 24, 42),
                                sim.validOutcome ? sf::Color(75, 225, 130) : sf::Color(245, 85, 85), 2.5f);

            sf::Text rHdr(font, sim.validOutcome ? "MISSION ACCOMPLISHED" : "MISSION FAILED", 34);
            rHdr.setFillColor(sim.validOutcome ? sf::Color(75, 225, 130) : sf::Color(245, 85, 85));
            auto rb = rHdr.getLocalBounds();
            rHdr.setOrigin({rb.position.x + rb.size.x * 0.5f, rb.position.y});
            rHdr.setPosition({WIN_W * 0.5f, 145.f});
            window.draw(rHdr);

            sf::Text mName(font, activeMeta.title + "  (" + sim.algorithmName + ")", 18);
            mName.setFillColor(sf::Color(220, 230, 248));
            auto mb = mName.getLocalBounds();
            mName.setOrigin({mb.position.x + mb.size.x * 0.5f, mb.position.y});
            mName.setPosition({WIN_W * 0.5f, 205.f});
            window.draw(mName);

            std::string starStr = "Stars Earned: ";
            for (int i = 0; i < 3; ++i) starStr += (i < sim.earnedStars) ? " * " : " . ";
            starStr += " (" + std::to_string(sim.earnedStars) + " / 3)";
            sf::Text stAward(font, starStr, 26);
            stAward.setFillColor(sf::Color(245, 205, 60));
            auto sab = stAward.getLocalBounds();
            stAward.setOrigin({sab.position.x + sab.size.x * 0.5f, sab.position.y});
            stAward.setPosition({WIN_W * 0.5f, 265.f});
            window.draw(stAward);

            std::string details =
                "Reference Answer:\n  " + sim.referenceSummary + "\n\n"
                "Validation & Explanation:\n  " + sim.explanation;
            if (sim.isRouteMission) {
                details += "\n\nMistakes: " + std::to_string(scoreManager.getMistakeCount()) +
                           "   |   Heat Budget: " + std::to_string(sim.heatCapacity);
            }
            sf::Text detTxt(font, details, 16);
            detTxt.setFillColor(sf::Color(215, 225, 242));
            detTxt.setPosition({270.f, 340.f});
            detTxt.setLineSpacing(1.45f);
            window.draw(detTxt);

            Renderer::drawButton(window, font, "Retry Mission [R]", WIN_W * 0.5f - 230.f, 560.f, 210.f, 50.f,
                                 Renderer::isInside(mx, my, WIN_W * 0.5f - 230.f, 560.f, 210.f, 50.f));
            Renderer::drawButton(window, font, "Campaign Map [Esc]", WIN_W * 0.5f + 20.f, 560.f, 210.f, 50.f,
                                 Renderer::isInside(mx, my, WIN_W * 0.5f + 20.f, 560.f, 210.f, 50.f),
                                 sf::Color(24, 92, 54), sf::Color(75, 225, 130), 15);
        }

        window.display();
    }

    return 0;
}

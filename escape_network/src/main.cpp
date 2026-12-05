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
#include "SaveManager.h"
#include "ScoreManager.h"
#include "StatePanel.h"
#include "Validator.h"
#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace EscapeNetwork;

namespace {

// Screen state constants (no enum / enum class allowed)
static const int SCREEN_MAIN_MENU    = 0;
static const int SCREEN_INSTRUCTIONS = 1;
static const int SCREEN_CAMPAIGN_MAP = 2;
static const int SCREEN_LEVEL_PLAY   = 3;
static const int SCREEN_RESULT       = 4;
static const int SCREEN_SETTINGS     = 5;

static inline int clampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline float clampFloat(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// Stretch-fill fullscreen view: maps the logical canvas across the full window
// viewport (0,0 to 1,1) with zero black bars on any monitor aspect ratio.
static inline sf::View makeLetterboxView(float logicalW, float logicalH,
                                         unsigned int /*winW*/, unsigned int /*winH*/) {
    sf::View view(sf::FloatRect({0.f, 0.f}, {logicalW, logicalH}));
    view.setViewport(sf::FloatRect({0.f, 0.f}, {1.f, 1.f}));
    return view;
}

// Exact same glyph-advance + kerning width measurement as D1's VaultHeist::Ui::textWidth
static inline float measureAdvanceWidth(const sf::Font& font, const std::string& s,
                                        unsigned int size, bool bold) {
    float curW = 0.f;
    float maxW = 0.f;
    char32_t prev = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        char32_t ch = static_cast<char32_t>(static_cast<unsigned char>(s[i]));
        if (ch == U'\r') continue;
        if (ch == U'\n') {
            if (curW > maxW) maxW = curW;
            curW = 0.f;
            prev = 0;
            continue;
        }
        if (prev != 0) curW += font.getKerning(prev, ch, size, bold);
        curW += font.getGlyph(ch, size, bold).advance;
        prev = ch;
    }
    return (curW > maxW) ? curW : maxW;
}

static std::string wrapTextToWidth(const sf::Font& font, const std::string& text,
                                   unsigned int size, float maxWidth, bool bold = false) {
    std::string out;
    std::string line;
    std::size_t i = 0;
    while (i <= text.size()) {
        std::size_t sp = text.find(' ', i);
        std::string word = (sp == std::string::npos) ? text.substr(i) : text.substr(i, sp - i);
        if (line.empty()) {
            line = word;
        } else if (measureAdvanceWidth(font, line + " " + word, size, bold) <= maxWidth) {
            line += " " + word;
        } else {
            if (!out.empty()) out += '\n';
            out += line;
            line = word;
        }
        if (sp == std::string::npos) break;
        i = sp + 1;
    }
    if (!line.empty()) {
        if (!out.empty()) out += '\n';
        out += line;
    }
    return out;
}

// Campaign Map ladder-graph geometry helpers (shared by renderer, click & hover handlers)
static const float CMAP_COL_X[2] = { 578.f, 978.f };
static const float CMAP_ROW_Y0   = 148.f;
static const float CMAP_ROW_STEP = 95.f;
static const float CMAP_NODE_R   = 30.f;
static const float CMAP_HIT_R    = 33.f;
static const float CMAP_ACT_X    = 48.f;
static const float CMAP_ACT_W    = 236.f;
static const float CMAP_ACT_H    = 52.f;

static inline void getCampaignNodeCenter(int idx, float& outX, float& outY) {
    int actIdx = idx / 2;
    int colIdx = idx % 2;
    outX = CMAP_COL_X[colIdx];
    outY = CMAP_ROW_Y0 + static_cast<float>(actIdx) * CMAP_ROW_STEP;
}

static inline int hitTestCampaignNode(float mx, float my, int count) {
    for (int i = 0; i < count; ++i) {
        float nx = 0.f, ny = 0.f;
        getCampaignNodeCenter(i, nx, ny);
        float dx = mx - nx;
        float dy = my - ny;
        if (dx * dx + dy * dy <= CMAP_HIT_R * CMAP_HIT_R) {
            return i;
        }
    }
    return -1;
}

static inline int hitTestCampaignAct(float mx, float my) {
    for (int a = 0; a < 5; ++a) {
        float rowY = CMAP_ROW_Y0 + static_cast<float>(a) * CMAP_ROW_STEP;
        if (Renderer::isInside(mx, my, CMAP_ACT_X, rowY - CMAP_ACT_H * 0.5f, CMAP_ACT_W, CMAP_ACT_H)) {
            return a;
        }
    }
    return -1;
}

struct AppPaths {
    std::filesystem::path exeDir;
    std::filesystem::path repoRoot;
    std::filesystem::path settingsFile;
    std::filesystem::path saveFile;
};

struct AppSettings {
    int volume;
    bool fullscreen;
    AppSettings() : volume(35), fullscreen(false) {}
};

AppPaths resolveAppPaths() {
    AppPaths p;
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        p.exeDir = std::filesystem::path(buf).parent_path();
    } else {
        p.exeDir = std::filesystem::current_path();
    }
#else
    p.exeDir = std::filesystem::current_path();
#endif

    auto findRootFrom = [](std::filesystem::path cur, std::filesystem::path& out) -> bool {
        for (int i = 0; i < 8; ++i) {
            if (std::filesystem::exists(cur / "CMakeLists.txt") &&
                std::filesystem::exists(cur / "assets")) {
                out = cur;
                return true;
            }
            std::filesystem::path parent = cur.parent_path();
            if (parent.empty() || parent == cur) break;
            cur = parent;
        }
        return false;
    };

    if (!findRootFrom(p.exeDir, p.repoRoot)) {
        if (!findRootFrom(std::filesystem::current_path(), p.repoRoot)) {
            p.repoRoot = p.exeDir;
        }
    }

    p.settingsFile = p.repoRoot / "vault_settings.json";
    p.saveFile = p.repoRoot / "escape_network_save.dat";
    return p;
}

std::string findAssetPath(const AppPaths& paths, const char* relPath) {
    const std::filesystem::path candidates[6] = {
        paths.exeDir / relPath,
        paths.repoRoot / relPath,
        std::filesystem::path(relPath),
        std::filesystem::path("..") / relPath,
        std::filesystem::path("../..") / relPath,
        std::filesystem::path("../../..") / relPath
    };
    for (int i = 0; i < 6; ++i) {
        if (std::filesystem::exists(candidates[i])) {
            return candidates[i].string();
        }
    }
    return std::string(relPath);
}

// Hand-rolled JSON reader/writer for shared vault_settings.json at repo root.
AppSettings loadAppSettings(const std::filesystem::path& settingsFile) {
    AppSettings s;
    std::ifstream in(settingsFile);
    if (!in.is_open()) return s;

    std::string content;
    std::string line;
    while (std::getline(in, line)) {
        content += line;
        content += '\n';
    }
    in.close();

    // Parse "volume": 0..100
    std::size_t keyPos = content.find("\"volume\"");
    if (keyPos != std::string::npos) {
        std::size_t colonPos = content.find(':', keyPos + 8);
        if (colonPos != std::string::npos) {
            std::size_t pos = colonPos + 1;
            while (pos < content.size() && std::isspace(static_cast<unsigned char>(content[pos]))) ++pos;
            if (pos < content.size()) {
                char* endPtr = nullptr;
                double parsed = std::strtod(content.c_str() + pos, &endPtr);
                if (endPtr != content.c_str() + pos) {
                    s.volume = clampInt(static_cast<int>(parsed + 0.5), 0, 100);
                }
            }
        }
    }

    // Parse "fullscreen": true | false
    std::size_t fsPos = content.find("\"fullscreen\"");
    if (fsPos != std::string::npos) {
        std::size_t colonPos = content.find(':', fsPos + 12);
        if (colonPos != std::string::npos) {
            std::size_t pos = colonPos + 1;
            while (pos < content.size() && std::isspace(static_cast<unsigned char>(content[pos]))) ++pos;
            if (pos + 4 <= content.size() && content.compare(pos, 4, "true") == 0) {
                s.fullscreen = true;
            } else if (pos + 5 <= content.size() && content.compare(pos, 5, "false") == 0) {
                s.fullscreen = false;
            }
        }
    }

    return s;
}

bool saveAppSettings(const std::filesystem::path& settingsFile, const AppSettings& s) {
    int clampedVol = clampInt(s.volume, 0, 100);
    std::ofstream out(settingsFile, std::ios::trunc);
    if (!out.is_open()) return false;
    out << "{\n";
    out << "  \"volume\": " << clampedVol << ",\n";
    out << "  \"fullscreen\": " << (s.fullscreen ? "true" : "false") << "\n";
    out << "}\n";
    out.close();
    return out.good();
}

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

// Fixed-capacity player selection tracker (no std::vector, no enum, no globals).
// Records the player's actual clicked vertices/edges so Validator checks what
// the player actually selected instead of substituting the reference answer.
struct PlayerSelection {
    static const int MAX_SEL = 64;
    static const int MAX_COLORS = 32;
    int vertices[MAX_SEL];
    int vertexCount;
    int edges[MAX_SEL];
    int edgeCount;
    int colors[MAX_COLORS];
    int colorCount;
    int pendingEdgeVertex;
    bool hasSelection;
    bool hadWrongClick;
    std::string lastFeedback;

    PlayerSelection() { reset(0); }

    void reset(int numVertices = 0) {
        vertexCount = 0;
        edgeCount = 0;
        colorCount = (numVertices > MAX_COLORS) ? MAX_COLORS : (numVertices < 0 ? 0 : numVertices);
        for (int i = 0; i < MAX_SEL; ++i) {
            vertices[i] = -1;
            edges[i] = -1;
        }
        for (int i = 0; i < MAX_COLORS; ++i) {
            colors[i] = -1;
        }
        pendingEdgeVertex = -1;
        hasSelection = false;
        hadWrongClick = false;
        lastFeedback = "";
    }

    bool containsVertex(int vid) const {
        for (int i = 0; i < vertexCount; ++i) {
            if (vertices[i] == vid) return true;
        }
        return false;
    }

    bool containsEdge(int eid) const {
        for (int i = 0; i < edgeCount; ++i) {
            if (edges[i] == eid) return true;
        }
        return false;
    }

    void toggleVertex(int vid) {
        for (int i = 0; i < vertexCount; ++i) {
            if (vertices[i] == vid) {
                for (int j = i; j + 1 < vertexCount; ++j) vertices[j] = vertices[j + 1];
                --vertexCount;
                return;
            }
        }
        if (vertexCount < MAX_SEL) vertices[vertexCount++] = vid;
    }

    void toggleEdge(int eid) {
        for (int i = 0; i < edgeCount; ++i) {
            if (edges[i] == eid) {
                for (int j = i; j + 1 < edgeCount; ++j) edges[j] = edges[j + 1];
                --edgeCount;
                return;
            }
        }
        if (edgeCount < MAX_SEL) edges[edgeCount++] = eid;
    }
};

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

int main(int argc, char** argv) {
    constexpr unsigned int WIN_W = 1280;
    constexpr unsigned int WIN_H = 800;

    bool captureEvidence = false;
    bool profileFps = false;
    std::string captureMenusDir;
    std::string verifyE2eDir;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--capture-evidence") == 0) {
            captureEvidence = true;
        } else if (std::strcmp(argv[i], "--profile-fps") == 0) {
            profileFps = true;
        } else if (std::strcmp(argv[i], "--capture-menus") == 0 && i + 1 < argc) {
            captureMenusDir = argv[++i];
        } else if (std::strcmp(argv[i], "--verify-e2e") == 0 && i + 1 < argc) {
            verifyE2eDir = argv[++i];
        }
    }
    const bool headlessMode = captureEvidence || profileFps || !captureMenusDir.empty();

    const AppPaths paths = resolveAppPaths();
    AppSettings settings = loadAppSettings(paths.settingsFile);

    // Load exact same fonts as D1 (Vault_Heist): Orbitron-Medium for headers, arial for body
    sf::Font bodyFont;
    bool bodyFontLoaded = bodyFont.openFromFile(findAssetPath(paths, "assets/fonts/arial.ttf")) ||
                          bodyFont.openFromFile("C:/Windows/Fonts/arial.ttf") ||
                          bodyFont.openFromFile("C:/Windows/Fonts/segoeui.ttf");
    if (!bodyFontLoaded) {
        std::cerr << "Warning: Could not load arial.ttf; body text may not render.\n";
    }

    sf::Font monoFont;
    bool monoFontLoaded = monoFont.openFromFile(findAssetPath(paths, "assets/fonts/Orbitron-Medium.ttf")) ||
                          monoFont.openFromFile("C:/Windows/Fonts/consola.ttf") ||
                          monoFont.openFromFile("C:/Windows/Fonts/cour.ttf");
    const sf::Font& menuFont = monoFontLoaded ? monoFont : bodyFont;

    // Load exact same menu & mission background images as D1 (scaled to logical WIN_W x WIN_H)
    sf::Texture vaultBgTex;
    bool vaultBgLoaded = vaultBgTex.loadFromFile(findAssetPath(paths, "assets/images/vault_door_bg.png"));
    if (vaultBgLoaded) vaultBgTex.setSmooth(true);
    std::optional<sf::Sprite> vaultBgSprite;
    if (vaultBgLoaded) {
        vaultBgSprite.emplace(vaultBgTex);
        vaultBgSprite->setPosition({0.f, 0.f});
        sf::Vector2u sz = vaultBgTex.getSize();
        if (sz.x > 0 && sz.y > 0) {
            vaultBgSprite->setScale({
                static_cast<float>(WIN_W) / static_cast<float>(sz.x),
                static_cast<float>(WIN_H) / static_cast<float>(sz.y)
            });
        }
    }

    sf::Texture missionBgTex;
    bool missionBgLoaded = missionBgTex.loadFromFile(findAssetPath(paths, "assets/images/mission_bg.png"));
    if (missionBgLoaded) missionBgTex.setSmooth(true);
    std::optional<sf::Sprite> missionBgSprite;
    if (missionBgLoaded) {
        missionBgSprite.emplace(missionBgTex);
        missionBgSprite->setPosition({0.f, 0.f});
        sf::Vector2u mSz = missionBgTex.getSize();
        if (mSz.x > 0 && mSz.y > 0) {
            missionBgSprite->setScale({
                static_cast<float>(WIN_W) / static_cast<float>(mSz.x),
                static_cast<float>(WIN_H) / static_cast<float>(mSz.y)
            });
        }
    }

    // Load exact same audio files as D1 (skipped in headless capture mode)
    sf::SoundBuffer menuClickBuf, campaignClickBuf, escBuf, missionStartBuf, levelCompleteBuf, levelFailBuf;
    std::optional<sf::Sound> menuClickSnd, campaignClickSnd, escSnd, missionStartSnd, levelCompleteSnd, levelFailSnd;
    sf::Music bgm;
    bool bgmLoaded = false;

    if (!headlessMode) {
        if (menuClickBuf.loadFromFile(findAssetPath(paths, "assets/sounds/click_hover_sound_for_main_menu.mp3"))) {
            menuClickSnd.emplace(menuClickBuf);
        }
        if (campaignClickBuf.loadFromFile(findAssetPath(paths, "assets/sounds/click_hover_sound_in_acts_menu_and_levels.mp3"))) {
            campaignClickSnd.emplace(campaignClickBuf);
        }
        if (escBuf.loadFromFile(findAssetPath(paths, "assets/sounds/ESC.mp3"))) {
            escSnd.emplace(escBuf);
        }
        if (missionStartBuf.loadFromFile(findAssetPath(paths, "assets/sounds/starting_new_mission.wav"))) {
            missionStartSnd.emplace(missionStartBuf);
        }
        if (levelCompleteBuf.loadFromFile(findAssetPath(paths, "assets/sounds/Level_completevictory.mp3"))) {
            levelCompleteSnd.emplace(levelCompleteBuf);
        }
        if (levelFailBuf.loadFromFile(findAssetPath(paths, "assets/sounds/Level_failalarm.wav"))) {
            levelFailSnd.emplace(levelFailBuf);
        }
        bgmLoaded = bgm.openFromFile(findAssetPath(paths, "assets/sounds/BGM.MP3")) ||
                    bgm.openFromFile(findAssetPath(paths, "assets/sounds/BGM.mp3"));
    }

    auto applyAudioVolume = [&](int vol) {
        float fv = static_cast<float>(clampInt(vol, 0, 100));
        if (bgmLoaded) bgm.setVolume(fv);
        if (menuClickSnd.has_value())     menuClickSnd->setVolume(fv);
        if (campaignClickSnd.has_value()) campaignClickSnd->setVolume(fv);
        if (escSnd.has_value())           escSnd->setVolume(fv);
        if (missionStartSnd.has_value())  missionStartSnd->setVolume(fv);
        if (levelCompleteSnd.has_value()) levelCompleteSnd->setVolume(fv);
        if (levelFailSnd.has_value())     levelFailSnd->setVolume(fv);
    };

    bool audioFxEnabled = true;

    auto playSfx = [&](std::optional<sf::Sound>& snd) {
        if (!headlessMode && audioFxEnabled && settings.volume > 0 && snd.has_value()) {
            snd->play();
        }
    };

    if (!headlessMode) {
        applyAudioVolume(settings.volume);
        if (bgmLoaded) {
            bgm.setLooping(true);
            bgm.play();
        }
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

    // Load persisted Deliverable 2 campaign progress (separate from D1's savegame.dat)
    if (!headlessMode) {
        EscapeSaveData saved;
        if (SaveManager::loadFromFile(paths.saveFile.string(), saved)) {
            for (int i = 0; i < CAMPAIGN_COUNT && i < EscapeSaveData::NUM_MISSIONS; ++i) {
                campaign[i].completed = saved.completed[i];
                campaign[i].stars = clampInt(saved.stars[i], 0, 3);
            }
        }
    }

    auto persistCampaignProgress = [&]() {
        if (headlessMode) return;
        EscapeSaveData out;
        for (int i = 0; i < CAMPAIGN_COUNT && i < EscapeSaveData::NUM_MISSIONS; ++i) {
            out.completed[i] = campaign[i].completed;
            out.stars[i] = clampInt(campaign[i].stars, 0, 3);
        }
        SaveManager::saveToFile(paths.saveFile.string(), out);
    };

    // Preload each mission's JSON metadata via LevelManager for the Campaign Map briefing box
    LevelMetadata campaignMeta[CAMPAIGN_COUNT];
    for (int i = 0; i < CAMPAIGN_COUNT; ++i) {
        Graph tmpGraph;
        std::string tmpErr;
        if (!levelManager.loadLevelById(campaign[i].levelId, tmpGraph, campaignMeta[i], tmpErr)) {
            campaignMeta[i].levelId = campaign[i].levelId;
            campaignMeta[i].act = campaign[i].act;
            campaignMeta[i].title = campaign[i].title;
            campaignMeta[i].conceptText = campaign[i].conceptText;
            campaignMeta[i].objective = campaign[i].conceptText;
        }
    }

    // Shared pooled text cache (eliminates per-frame HarfBuzz text shaping across all screens)
    TextCache textCache;
    std::string liveFpsStr = "FPS: --";

    // Precompute static Campaign Map strings & wrapped objectives once (never per frame)
    const char* cmapActHead[5] = { "ACT 1", "ACT 2", "ACT 3", "ACT 4", "ACT 5" };
    const char* cmapActTheme[5] = {
        "  RECONNAISSANCE  (Representations, BFS/DFS, Components, Cycles)",
        "  SHORTEST ESCAPE  (Dijkstra & Bellman-Ford)",
        "  INFRASTRUCTURE MST  (Kruskal + Union-Find & Prim)",
        "  COORDINATION  (Topological Sort & Bipartite Two-Colouring)",
        "  BOTTLENECKS & FLOW  (Bridges/Articulation & Edmonds-Karp)"
    };
    std::string cmapCodeStr[CAMPAIGN_COUNT];
    std::string cmapShortTitle[CAMPAIGN_COUNT];
    std::string cmapFullTitle[CAMPAIGN_COUNT];
    std::string cmapConceptLine[CAMPAIGN_COUNT];
    std::string cmapWrappedObj[CAMPAIGN_COUNT];
    float cmapTitleW[CAMPAIGN_COUNT];
    for (int i = 0; i < CAMPAIGN_COUNT; ++i) {
        cmapCodeStr[i] = std::to_string((i / 2) + 1) + "." + std::to_string((i % 2) + 1);
        std::string mTitle = campaignMeta[i].title.empty() ? std::string(campaign[i].title) : campaignMeta[i].title;
        std::string mConcept = campaignMeta[i].conceptText.empty() ? std::string(campaign[i].conceptText) : campaignMeta[i].conceptText;
        std::string mObj = campaignMeta[i].objective.empty() ? mConcept : campaignMeta[i].objective;
        cmapFullTitle[i] = mTitle;
        cmapConceptLine[i] = "  //  " + mConcept;
        cmapWrappedObj[i] = wrapTextToWidth(bodyFont, "Objective: " + mObj, 15, 1140.f, false);
        cmapTitleW[i] = measureAdvanceWidth(menuFont, mTitle, 17, true);
        std::string sTitle = mTitle;
        if (sTitle.size() > 4 && sTitle[1] == '.' && sTitle[3] == ' ') {
            sTitle = sTitle.substr(4);
        }
        cmapShortTitle[i] = sTitle;
    }
    std::string cmapActHeaderSlash[5];
    std::string cmapActInfo[5];
    float cmapActHeaderW[5];
    for (int a = 0; a < 5; ++a) {
        cmapActHeaderSlash[a] = std::string(cmapActHead[a]) + "  //";
        cmapActHeaderW[a] = measureAdvanceWidth(menuFont, cmapActHeaderSlash[a], 17, true);
        cmapActInfo[a] = "Missions in this Act:  " + cmapFullTitle[a * 2] + "   |   " + cmapFullTitle[a * 2 + 1] +
                         "\nHover a mission node directly to inspect its objective, or click a node to deploy.";
    }
    const std::string cmapDoneStatusStr[4] = {
        "[0/3 *] COMPLETED", "[1/3 *] COMPLETED", "[2/3 *] COMPLETED", "[3/3 *] COMPLETED"
    };
    const std::string cmapDoneBadgeStr[4] = {
        "COMPLETED  [0/3 *]  -  CLICK TO REPLAY",
        "COMPLETED  [1/3 *]  -  CLICK TO REPLAY",
        "COMPLETED  [2/3 *]  -  CLICK TO REPLAY",
        "COMPLETED  [3/3 *]  -  CLICK TO REPLAY"
    };
    const std::string cmapReadyStatusStr = "[READY]";
    const std::string cmapReadyBadgeStr  = "STATUS: READY  -  CLICK NODE TO DEPLOY";
    const std::string cmapDefaultHintStr =
        "Hover over an ACT on the left to highlight its mission pair and connecting edge.\n"
        "Hover any mission node (1.1 - 5.2) to read its title and objective, then click to deploy.";

    int currentScreen = SCREEN_MAIN_MENU;
    int menuSelectedIdx = 0;
    int activeCampaignIdx = -1;
    Graph activeGraph;
    LevelMetadata activeMeta;
    GraphVisuals activeVisuals;
    PlayerSelection playerSel;
    int selectedVertexId = -1;
    int hintIdx = 0;
    bool level12DfsMode = false;
    bool autoRunning = false;
    bool autoRunFinishPending = false;
    float autoRunAccum = 0.0f;
    static const float AUTO_STEP_INTERVAL = 0.50f;
    std::string statusText = "Select a mission from the Campaign Map to begin.";

    // Real functional settings state (no globals, no enums)
    bool showNodeBadges = true;
    bool showBgGrid = true;
    bool autoPlayAnimation = true;
    int targetFps = 60;
    bool resetConfirmPending = false;
    bool draggingVolume = false;
    std::string settingsNotice = "";
    unsigned int curWinW = WIN_W;
    unsigned int curWinH = WIN_H;
    std::string cachedLevelHdrStr = "";
    unsigned int cachedLevelHdrSize = 17;

    // Settings panel geometry (exact D1 SCREEN_SETTINGS layout adapted to 1280x800)
    const float setPanelW = 720.f;
    const float setPanelH = 520.f;
    const float setPanelX = (static_cast<float>(WIN_W) - setPanelW) * 0.5f;
    const float setPanelY = 104.f;
    const float setRowW   = 560.f;
    const float setRowH   = 42.f;
    const float setRowX   = (static_cast<float>(WIN_W) - setRowW) * 0.5f;
    const float volBoxY   = setPanelY + 76.f;
    const float volBoxH   = 62.f;
    const float volSliderX = setRowX + 20.f;
    const float volSliderY = volBoxY + 38.f;
    const float volSliderW = setRowW - 40.f;
    const float volSliderH = 10.f;
    const float fxRowY    = setPanelY + 150.f;
    const float badgeRowY = setPanelY + 202.f;
    const float gridRowY  = setPanelY + 254.f;
    const float animRowY  = setPanelY + 306.f;
    const float fpsRowY   = setPanelY + 358.f;
    const float resetRowY = setPanelY + 422.f;
    const float setRetW   = 300.f;
    const float setRetH   = 48.f;
    const float setRetX   = static_cast<float>(WIN_W) * 0.5f - setRetW * 0.5f;
    const float setRetY   = 648.f;

    // Populate per-mission node info badges (drawn below each vertex when showNodeBadges == true)
    auto populateNodeBadges = [&](int levelId, const Graph& graph, GraphVisuals& visuals,
                                  const PlayerSelection* sel = nullptr) {
        if (!visuals.vertexBadges || visuals.vertexCount <= 0) return;
        const int n = visuals.vertexCount;
        for (int i = 0; i < n; ++i) visuals.vertexBadges[i] = "";

        if (levelId == 11 || levelId == Level3_1::LEVEL_ID || levelId == Level5_1::LEVEL_ID) {
            for (int i = 0; i < n; ++i) {
                visuals.vertexBadges[i] = "deg:" + std::to_string(graph.getNeighbors(i).size());
            }
        } else if (levelId == Level1_2::LEVEL_ID) {
            std::vector<std::vector<int>> comps = graph.getConnectedComponents();
            for (std::size_t c = 0; c < comps.size(); ++c) {
                for (std::size_t j = 0; j < comps[c].size(); ++j) {
                    int vid = comps[c][j];
                    if (vid >= 0 && vid < n) {
                        visuals.vertexBadges[vid] = "c" + std::to_string(c);
                    }
                }
            }
        } else if (levelId == Level2_1::LEVEL_ID) {
            DijkstraResult dr = dijkstra(graph, Level2_1::DEFAULT_SOURCE_VERTEX);
            for (int i = 0; i < n; ++i) {
                if (i < static_cast<int>(dr.dist.size()) && dr.dist[i] < 1e15) {
                    visuals.vertexBadges[i] = "d:" + std::to_string(static_cast<int>(std::round(dr.dist[i])));
                } else {
                    visuals.vertexBadges[i] = "d:INF";
                }
            }
        } else if (levelId == Level2_2::LEVEL_ID) {
            BellmanFordResult bfr = bellmanFord(graph, Level2_2::DEFAULT_SOURCE_VERTEX);
            for (int i = 0; i < n; ++i) {
                if (i < static_cast<int>(bfr.dist.size()) && bfr.dist[i] < 1e15) {
                    visuals.vertexBadges[i] = "d:" + std::to_string(static_cast<int>(std::round(bfr.dist[i])));
                } else {
                    visuals.vertexBadges[i] = "d:INF";
                }
            }
        } else if (levelId == Level3_2::LEVEL_ID) {
            for (int i = 0; i < n; ++i) {
                const auto& nbrs = graph.getNeighbors(i);
                bool hasEdge = false;
                double bestW = 0.0;
                for (std::size_t k = 0; k < nbrs.size(); ++k) {
                    const Edge* ep = graph.getEdge(nbrs[k].edgeId);
                    if (ep && (!hasEdge || ep->weight < bestW)) {
                        bestW = ep->weight;
                        hasEdge = true;
                    }
                }
                visuals.vertexBadges[i] = hasEdge
                    ? ("min:" + std::to_string(static_cast<int>(std::round(bestW))))
                    : "min:-";
            }
        } else if (levelId == Level4_1::LEVEL_ID) {
            int inDeg[SimStep::MAX_V];
            for (int i = 0; i < SimStep::MAX_V; ++i) inDeg[i] = 0;
            const int eCount = graph.getEdgeCount();
            for (int ei = 0; ei < eCount; ++ei) {
                const Edge* ep = graph.getEdge(ei);
                if (ep && ep->directed && ep->to >= 0 && ep->to < SimStep::MAX_V) {
                    inDeg[ep->to]++;
                }
            }
            for (int i = 0; i < n && i < SimStep::MAX_V; ++i) {
                visuals.vertexBadges[i] = "in:" + std::to_string(inDeg[i]);
            }
        } else if (levelId == Level4_2::LEVEL_ID) {
            for (int i = 0; i < n; ++i) {
                if (sel && sel->hasSelection && i < PlayerSelection::MAX_COLORS && sel->colors[i] >= 0) {
                    visuals.vertexBadges[i] = (sel->colors[i] == 0) ? "T:A" : "T:B";
                } else if (visuals.vertexStates && visuals.vertexStates[i] == VS_FRONTIER) {
                    visuals.vertexBadges[i] = "T:A";
                } else if (visuals.vertexStates && visuals.vertexStates[i] == VS_ACCEPTED) {
                    visuals.vertexBadges[i] = "T:B";
                } else {
                    visuals.vertexBadges[i] = "T:?";
                }
            }
        } else if (levelId == Level5_2::LEVEL_ID) {
            for (int i = 0; i < n; ++i) {
                if (i == Level5_2::DEFAULT_SOURCE_VERTEX) {
                    visuals.vertexBadges[i] = "SRC";
                } else if (i == Level5_2::DEFAULT_TARGET_VERTEX) {
                    visuals.vertexBadges[i] = "SNK";
                } else {
                    double capSum = 0.0;
                    const auto& nbrs = graph.getNeighbors(i);
                    for (std::size_t k = 0; k < nbrs.size(); ++k) {
                        const Edge* ep = graph.getEdge(nbrs[k].edgeId);
                        if (ep) capSum += ep->capacity;
                    }
                    visuals.vertexBadges[i] = "cap:" + std::to_string(static_cast<int>(std::round(capSum)));
                }
            }
        }
    };

    // Main Menu geometry (exact D1 plain-list layout from src/run/run_render.inc)
    static const int MENU_ITEM_COUNT = 4;
    const char* menuItems[MENU_ITEM_COUNT] = {
        "1.  START CAMPAIGN",
        "2.  INSTRUCTIONS",
        "3.  SETTINGS",
        "4.  EXIT"
    };

    auto configureValidatorForLevel = [&](int levelId) {
        if (levelId == 11) {
            validator.configure(11);
        } else if (levelId == Level1_2::LEVEL_ID) {
            validator.configure(Level1_2::LEVEL_ID, Level1_2::DEFAULT_START_VERTEX, -1,
                                level12DfsMode ? Validator::MODE_DFS : Validator::MODE_BFS);
        } else if (levelId == Level2_1::LEVEL_ID) {
            validator.configure(Level2_1::LEVEL_ID, Level2_1::DEFAULT_SOURCE_VERTEX, Level2_1::DEFAULT_TARGET_VERTEX);
        } else if (levelId == Level2_2::LEVEL_ID) {
            validator.configure(Level2_2::LEVEL_ID, Level2_2::DEFAULT_SOURCE_VERTEX, Level2_2::DEFAULT_TARGET_VERTEX);
        } else if (levelId == Level3_1::LEVEL_ID) {
            validator.configure(Level3_1::LEVEL_ID);
        } else if (levelId == Level3_2::LEVEL_ID) {
            validator.configure(Level3_2::LEVEL_ID, Level3_2::DEFAULT_START_VERTEX);
        } else if (levelId == Level4_1::LEVEL_ID) {
            validator.configure(Level4_1::LEVEL_ID);
        } else if (levelId == Level4_2::LEVEL_ID) {
            validator.configure(Level4_2::LEVEL_ID);
        } else if (levelId == Level5_1::LEVEL_ID) {
            validator.configure(Level5_1::LEVEL_ID);
        } else if (levelId == Level5_2::LEVEL_ID) {
            validator.configure(Level5_2::LEVEL_ID, Level5_2::DEFAULT_SOURCE_VERTEX, Level5_2::DEFAULT_TARGET_VERTEX);
        }
    };

    auto openMission = [&](int idx) -> bool {
        if (idx < 0 || idx >= CAMPAIGN_COUNT) return false;
        Graph loadedGraph;
        LevelMetadata loadedMeta;
        std::string err;
        if (!levelManager.loadLevelById(campaign[idx].levelId, loadedGraph, loadedMeta, err)) {
            statusText = "Error loading level: " + err;
            return false;
        }
        activeCampaignIdx = idx;
        activeGraph = loadedGraph;
        activeMeta = loadedMeta;
        activeVisuals.resizeFor(activeGraph);
        playerSel.reset(activeGraph.getVertexCount());
        selectedVertexId = -1;
        hintIdx = 0;
        autoRunning = false;
        autoRunFinishPending = false;
        autoRunAccum = 0.0f;
        scoreManager.reset();
        validator.reset();
        statePanel.reset();
        configureValidatorForLevel(campaign[idx].levelId);
        buildMissionSimulation(campaign[idx].levelId, activeGraph, validator, scoreManager, sim, level12DfsMode);
        populateNodeBadges(campaign[idx].levelId, activeGraph, activeVisuals, &playerSel);
        statePanel.setAlgorithm(sim.algorithmName, sim.stepCount);
        statusText = activeMeta.startStatus.empty() ? activeMeta.objective : activeMeta.startStatus;
        currentScreen = SCREEN_LEVEL_PLAY;
        playSfx(missionStartSnd);
        return true;
    };

    // Validate the player's actual clicked selection (never silently substituting the reference answer).
    auto evaluatePlayerSubmission = [&]() {
        if (!playerSel.hasSelection || activeCampaignIdx < 0 || activeCampaignIdx >= CAMPAIGN_COUNT) {
            return;
        }
        const int lid = campaign[activeCampaignIdx].levelId;
        ValidationResult vr;

        if (lid == 11) {
            const int n = activeGraph.getVertexCount();
            bool seen[PlayerSelection::MAX_COLORS];
            for (int i = 0; i < PlayerSelection::MAX_COLORS; ++i) seen[i] = false;
            int uniqueCount = 0;
            bool badVertex = false;
            for (int i = 0; i < playerSel.vertexCount; ++i) {
                int v = playerSel.vertices[i];
                if (v < 0 || v >= n || v >= PlayerSelection::MAX_COLORS) {
                    badVertex = true;
                } else if (!seen[v]) {
                    seen[v] = true;
                    ++uniqueCount;
                }
            }
            if (badVertex) {
                vr = ValidationResult{false, "Selected invalid vertex ID"};
            } else if (uniqueCount < n) {
                vr = ValidationResult{
                    false,
                    "Only inspected " + std::to_string(uniqueCount) + "/" + std::to_string(n) +
                        " junctions. Inspect every junction before submitting."
                };
            } else {
                GraphSummary gs = Level1_1::getSummary(activeGraph);
                std::vector<int> summarySeq;
                summarySeq.push_back(gs.vertexCount);
                summarySeq.push_back(gs.edgeCount);
                summarySeq.push_back(gs.connected ? 1 : 0);
                summarySeq.push_back(gs.hasCycle ? 1 : 0);
                vr = validator.validateSubmission(activeGraph, summarySeq);
            }
        } else if (lid == Level1_2::LEVEL_ID || lid == Level2_1::LEVEL_ID ||
                   lid == Level2_2::LEVEL_ID || lid == Level4_1::LEVEL_ID) {
            std::vector<int> seq;
            for (int i = 0; i < playerSel.vertexCount; ++i) seq.push_back(playerSel.vertices[i]);
            vr = validator.validateSubmission(activeGraph, seq);
        } else if (lid == Level3_1::LEVEL_ID || lid == Level3_2::LEVEL_ID) {
            std::vector<int> seq;
            for (int i = 0; i < playerSel.edgeCount; ++i) seq.push_back(playerSel.edges[i]);
            vr = validator.validateSubmission(activeGraph, seq);
        } else if (lid == Level4_2::LEVEL_ID) {
            std::vector<int> cols;
            const int n = activeGraph.getVertexCount();
            for (int i = 0; i < n && i < PlayerSelection::MAX_COLORS; ++i) {
                cols.push_back(playerSel.colors[i]);
            }
            vr = validator.validateSubmission(activeGraph, cols);
        } else if (lid == Level5_1::LEVEL_ID) {
            std::vector<int> packed;
            packed.push_back(playerSel.edgeCount);
            for (int i = 0; i < playerSel.edgeCount; ++i) packed.push_back(playerSel.edges[i]);
            for (int i = 0; i < playerSel.vertexCount; ++i) packed.push_back(playerSel.vertices[i]);
            vr = validator.validateSubmission(activeGraph, packed);
        } else if (lid == Level5_2::LEVEL_ID) {
            if (playerSel.edgeCount <= 0) {
                vr = ValidationResult{false, "No min-cut edges selected (clicked vertices/edges did not form a valid min-cut)."};
            } else {
                double cutCap = 0.0;
                std::vector<int> cutIds;
                for (int i = 0; i < playerSel.edgeCount; ++i) {
                    int eid = playerSel.edges[i];
                    cutIds.push_back(eid);
                    const Edge* e = activeGraph.getEdge(eid);
                    if (e) cutCap += e->capacity;
                }
                vr = validator.validateMaxFlow(activeGraph, cutCap, cutIds);
            }
        }

        sim.validOutcome = vr.valid;
        if (!vr.valid) {
            sim.earnedStars = 0;
            sim.explanation = "Selection REJECTED: " + vr.message;
        } else {
            if (sim.isRouteMission) {
                double routeCost = 0.0;
                for (int i = 0; i + 1 < playerSel.vertexCount; ++i) {
                    int eid = findEdgeBetween(activeGraph, playerSel.vertices[i], playerSel.vertices[i + 1]);
                    const Edge* ep = (eid >= 0) ? activeGraph.getEdge(eid) : nullptr;
                    if (ep) routeCost += ep->weight;
                }
                int routeHeat = static_cast<int>(std::round(routeCost));
                if (routeHeat < 0) routeHeat = 0;
                routeHeat += scoreManager.getHeatUsed();
                sim.earnedStars = scoreManager.calculateRouteStars(
                    routeCost, routeCost, routeHeat, sim.heatCapacity, true);
            } else {
                sim.earnedStars = scoreManager.calculateNonRouteStars(true, 2);
            }
            sim.explanation = "Selection VERIFIED: " + vr.message;
        }
    };

    auto finishMission = [&]() {
        autoRunning = false;
        autoRunFinishPending = false;
        autoRunAccum = 0.0f;

        if (playerSel.hasSelection) {
            evaluatePlayerSubmission();
        }

        if (activeCampaignIdx >= 0 && activeCampaignIdx < CAMPAIGN_COUNT) {
            if (sim.validOutcome) {
                campaign[activeCampaignIdx].completed = true;
                if (sim.earnedStars > campaign[activeCampaignIdx].stars) {
                    campaign[activeCampaignIdx].stars = sim.earnedStars;
                }
                persistCampaignProgress();
            }
        }
        currentScreen = SCREEN_RESULT;
        playSfx(sim.validOutcome ? levelCompleteSnd : levelFailSnd);
    };

    auto stepSimulation = [&]() {
        if (sim.stepCount <= 0) return;
        if (sim.currentStep < sim.stepCount) {
            applySimStepToVisuals(sim, sim.currentStep, activeVisuals);
            if (activeCampaignIdx >= 0 && activeCampaignIdx < CAMPAIGN_COUNT) {
                populateNodeBadges(campaign[activeCampaignIdx].levelId, activeGraph, activeVisuals, &playerSel);
            }
            statusText = "Step " + std::to_string(sim.currentStep + 1) + "/" +
                         std::to_string(sim.stepCount) + ": " + sim.steps[sim.currentStep].label;
            sim.currentStep++;
        } else {
            finishMission();
        }
    };

    auto startAutoRun = [&]() {
        if (sim.stepCount <= 0) {
            finishMission();
            return;
        }
        if (autoRunning) return;
        if (sim.currentStep >= sim.stepCount) {
            sim.currentStep = 0;
        }
        autoRunning = true;
        autoRunFinishPending = false;
        autoRunAccum = 0.0f;
        // Advance the first step immediately for instant visual feedback
        applySimStepToVisuals(sim, sim.currentStep, activeVisuals);
        if (activeCampaignIdx >= 0 && activeCampaignIdx < CAMPAIGN_COUNT) {
            populateNodeBadges(campaign[activeCampaignIdx].levelId, activeGraph, activeVisuals, &playerSel);
        }
        statusText = "Running " + std::to_string(sim.currentStep + 1) + "/" +
                     std::to_string(sim.stepCount) + ": " + sim.steps[sim.currentStep].label;
        sim.currentStep++;
        if (sim.currentStep >= sim.stepCount) {
            autoRunFinishPending = true;
        }
        playSfx(campaignClickSnd);
    };

    auto runToCompletion = [&]() {
        if (sim.stepCount > 0) {
            sim.currentStep = sim.stepCount;
            applySimStepToVisuals(sim, sim.stepCount - 1, activeVisuals);
            if (activeCampaignIdx >= 0 && activeCampaignIdx < CAMPAIGN_COUNT) {
                populateNodeBadges(campaign[activeCampaignIdx].levelId, activeGraph, activeVisuals, &playerSel);
            }
        }
        finishMission();
    };

    // Respects Settings -> Operation Animation Mode (AUTO-PLAY vs INSTANT)
    auto triggerRunAction = [&]() {
        if (autoPlayAnimation) {
            startAutoRun();
        } else {
            runToCompletion();
        }
    };

    // Capture the player's actual vertex/edge clicks and validate immediately without
    // silently correcting wrong choices.
    auto handleCanvasClick = [&](float cx, float cy) {
        if (activeCampaignIdx < 0 || activeCampaignIdx >= CAMPAIGN_COUNT) return;
        const int lid = campaign[activeCampaignIdx].levelId;

        int hitV = renderer.hitTestVertex(activeGraph, cx, cy, 40.f, 110.f);
        int hitE = (hitV < 0) ? renderer.hitTestEdge(activeGraph, cx, cy, 40.f, 110.f) : -1;
        if (hitV < 0 && hitE < 0) return;

        autoRunning = false;
        autoRunFinishPending = false;
        autoRunAccum = 0.0f;

        if (!playerSel.hasSelection) {
            activeVisuals.resizeFor(activeGraph);
            populateNodeBadges(lid, activeGraph, activeVisuals, &playerSel);
            playerSel.hasSelection = true;
        }

        // Edge-first missions: 3.1 (Kruskal), 3.2 (Prim)
        if (lid == Level3_1::LEVEL_ID || lid == Level3_2::LEVEL_ID) {
            int chosenEdge = hitE;
            if (chosenEdge < 0 && hitV >= 0) {
                selectedVertexId = hitV;
                if (playerSel.pendingEdgeVertex < 0) {
                    playerSel.pendingEdgeVertex = hitV;
                    if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                        activeVisuals.vertexStates[hitV] = VS_CURRENT;
                    }
                    statusText = "Selected endpoint [" + std::to_string(hitV) + "]. Click a second vertex or click an edge directly.";
                    playSfx(campaignClickSnd);
                    return;
                } else {
                    int prevV = playerSel.pendingEdgeVertex;
                    playerSel.pendingEdgeVertex = -1;
                    chosenEdge = findEdgeBetween(activeGraph, prevV, hitV);
                    if (chosenEdge < 0) {
                        scoreManager.recordMistake();
                        playerSel.hadWrongClick = true;
                        if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                            activeVisuals.vertexStates[hitV] = VS_REJECTED;
                        }
                        statusText = "WRONG: No edge exists between vertex " + std::to_string(prevV) +
                                     " and vertex " + std::to_string(hitV) + ".";
                        playerSel.lastFeedback = statusText;
                        playSfx(levelFailSnd);
                        return;
                    }
                }
            }
            if (chosenEdge >= 0) {
                if (playerSel.edgeCount < PlayerSelection::MAX_SEL) {
                    playerSel.edges[playerSel.edgeCount++] = chosenEdge;
                }
                ValidationResult stepRes = validator.validateStep(activeGraph, chosenEdge);
                const Edge* ep = activeGraph.getEdge(chosenEdge);
                if (stepRes.valid) {
                    if (activeVisuals.edgeStates && chosenEdge < activeVisuals.edgeCount) {
                        activeVisuals.edgeStates[chosenEdge] = VS_ACCEPTED;
                    }
                    if (ep && activeVisuals.vertexStates) {
                        if (ep->from < activeVisuals.vertexCount) activeVisuals.vertexStates[ep->from] = VS_ACCEPTED;
                        if (ep->to < activeVisuals.vertexCount) activeVisuals.vertexStates[ep->to] = VS_ACCEPTED;
                    }
                    statusText = stepRes.message;
                    playerSel.lastFeedback = statusText;
                    playSfx(campaignClickSnd);
                } else {
                    scoreManager.recordMistake();
                    playerSel.hadWrongClick = true;
                    if (activeVisuals.edgeStates && chosenEdge < activeVisuals.edgeCount) {
                        activeVisuals.edgeStates[chosenEdge] = VS_REJECTED;
                    }
                    statusText = "WRONG: " + stepRes.message;
                    playerSel.lastFeedback = statusText;
                    playSfx(levelFailSnd);
                }
            }
            return;
        }

        // Level 4.2: Bipartite 2-Colouring (click vertex to toggle Team A / Team B)
        if (lid == Level4_2::LEVEL_ID && hitV >= 0) {
            selectedVertexId = hitV;
            if (hitV < PlayerSelection::MAX_COLORS) {
                playerSel.colors[hitV] = (playerSel.colors[hitV] == 0) ? 1 : 0;
                int c = playerSel.colors[hitV];
                if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                    activeVisuals.vertexStates[hitV] = (c == 0) ? VS_FRONTIER : VS_ACCEPTED;
                }
                if (activeVisuals.vertexBadges && hitV < activeVisuals.vertexCount) {
                    activeVisuals.vertexBadges[hitV] = (c == 0) ? "T:A" : "T:B";
                }
                // Check for monochromatic edge conflicts
                bool conflict = false;
                const int eCount = activeGraph.getEdgeCount();
                for (int ei = 0; ei < eCount; ++ei) {
                    const Edge* ep = activeGraph.getEdge(ei);
                    if (!ep) continue;
                    int cu = (ep->from < PlayerSelection::MAX_COLORS) ? playerSel.colors[ep->from] : -1;
                    int cv = (ep->to < PlayerSelection::MAX_COLORS) ? playerSel.colors[ep->to] : -1;
                    if (cu >= 0 && cv >= 0 && cu == cv) {
                        if (activeVisuals.edgeStates && ei < activeVisuals.edgeCount) {
                            activeVisuals.edgeStates[ei] = VS_REJECTED;
                        }
                        if (ep->from == hitV || ep->to == hitV) conflict = true;
                    } else if (activeVisuals.edgeStates && ei < activeVisuals.edgeCount) {
                        activeVisuals.edgeStates[ei] = (cu >= 0 && cv >= 0) ? VS_ACCEPTED : VS_UNVISITED;
                    }
                }
                if (conflict) {
                    scoreManager.recordMistake();
                    playerSel.hadWrongClick = true;
                    statusText = "WRONG: Vertex " + std::to_string(hitV) +
                                 " conflicts with an adjacent vertex in the same team!";
                    playerSel.lastFeedback = statusText;
                    playSfx(levelFailSnd);
                } else {
                    statusText = "Assigned vertex " + std::to_string(hitV) + " to " +
                                 (c == 0 ? "Team A (Blue)" : "Team B (Green)") +
                                 ". Click again to switch team, or Submit [S].";
                    playerSel.lastFeedback = statusText;
                    playSfx(campaignClickSnd);
                }
            }
            return;
        }

        // Level 5.1: Bridges (edge click) & Articulation Points (vertex click)
        if (lid == Level5_1::LEVEL_ID) {
            WeakPointReport rep = Level5_1::analyzeWeakPoints(activeGraph);
            if (hitV >= 0) {
                selectedVertexId = hitV;
                playerSel.toggleVertex(hitV);
                bool nowSelected = playerSel.containsVertex(hitV);
                bool isAp = false;
                for (std::size_t i = 0; i < rep.articulationPoints.size(); ++i) {
                    if (rep.articulationPoints[i] == hitV) isAp = true;
                }
                if (!nowSelected) {
                    if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                        activeVisuals.vertexStates[hitV] = VS_UNVISITED;
                    }
                    statusText = "Deselected vertex " + std::to_string(hitV) + ".";
                    playSfx(campaignClickSnd);
                } else if (isAp) {
                    if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                        activeVisuals.vertexStates[hitV] = VS_ACCEPTED;
                    }
                    statusText = "Selected articulation point vertex " + std::to_string(hitV) + ".";
                    playerSel.lastFeedback = statusText;
                    playSfx(campaignClickSnd);
                } else {
                    scoreManager.recordMistake();
                    playerSel.hadWrongClick = true;
                    if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                        activeVisuals.vertexStates[hitV] = VS_REJECTED;
                    }
                    statusText = "WRONG: Vertex " + std::to_string(hitV) + " is NOT an articulation point.";
                    playerSel.lastFeedback = statusText;
                    playSfx(levelFailSnd);
                }
            } else if (hitE >= 0) {
                playerSel.toggleEdge(hitE);
                bool nowSelected = playerSel.containsEdge(hitE);
                bool isBr = false;
                for (std::size_t i = 0; i < rep.bridges.size(); ++i) {
                    if (rep.bridges[i].id == hitE) isBr = true;
                }
                if (!nowSelected) {
                    if (activeVisuals.edgeStates && hitE < activeVisuals.edgeCount) {
                        activeVisuals.edgeStates[hitE] = VS_UNVISITED;
                    }
                    statusText = "Deselected edge " + std::to_string(hitE) + ".";
                    playSfx(campaignClickSnd);
                } else if (isBr) {
                    if (activeVisuals.edgeStates && hitE < activeVisuals.edgeCount) {
                        activeVisuals.edgeStates[hitE] = VS_ACCEPTED;
                    }
                    statusText = "Selected bridge edge " + std::to_string(hitE) + ".";
                    playerSel.lastFeedback = statusText;
                    playSfx(campaignClickSnd);
                } else {
                    scoreManager.recordMistake();
                    playerSel.hadWrongClick = true;
                    if (activeVisuals.edgeStates && hitE < activeVisuals.edgeCount) {
                        activeVisuals.edgeStates[hitE] = VS_REJECTED;
                    }
                    statusText = "WRONG: Edge " + std::to_string(hitE) + " is NOT a bridge.";
                    playerSel.lastFeedback = statusText;
                    playSfx(levelFailSnd);
                }
            }
            return;
        }

        // Level 5.2: Escape Capacity (min-cut edge selection)
        if (lid == Level5_2::LEVEL_ID) {
            if (hitE >= 0) {
                playerSel.toggleEdge(hitE);
                bool nowSelected = playerSel.containsEdge(hitE);
                const Edge* ep = activeGraph.getEdge(hitE);
                if (activeVisuals.edgeStates && hitE < activeVisuals.edgeCount) {
                    activeVisuals.edgeStates[hitE] = nowSelected ? VS_CURRENT : VS_UNVISITED;
                    if (activeVisuals.edgeFlow) {
                        activeVisuals.edgeFlow[hitE] = (nowSelected && ep) ? ep->capacity : 0.0;
                    }
                }
                statusText = (nowSelected ? "Selected min-cut edge " : "Deselected edge ") +
                             std::to_string(hitE) + " (total selected: " + std::to_string(playerSel.edgeCount) + ").";
                playerSel.lastFeedback = statusText;
                playSfx(campaignClickSnd);
            } else if (hitV >= 0) {
                selectedVertexId = hitV;
                if (playerSel.vertexCount < PlayerSelection::MAX_SEL) {
                    playerSel.vertices[playerSel.vertexCount++] = hitV;
                }
                if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                    activeVisuals.vertexStates[hitV] = VS_CURRENT;
                }
                statusText = "Selected vertex [" + std::to_string(hitV) + "]. Click edges to mark the min-cut, then Submit [S].";
                playerSel.lastFeedback = statusText;
                playSfx(campaignClickSnd);
            }
            return;
        }

        // Vertex-sequence missions: 1.1, 1.2, 2.1, 2.2, 4.1
        if (hitV < 0) return;
        selectedVertexId = hitV;

        if (lid == 11) {
            if (playerSel.vertexCount < PlayerSelection::MAX_SEL) {
                playerSel.vertices[playerSel.vertexCount++] = hitV;
            }
            if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                activeVisuals.vertexStates[hitV] = VS_ACCEPTED;
            }
            const Vertex* vPtr = activeGraph.getVertex(hitV);
            const auto& nbrs = activeGraph.getNeighbors(hitV);
            statusText = "Inspected [" + std::to_string(hitV) + "] " +
                         (vPtr ? vPtr->label : "") +
                         " | Degree/Neighbors: " + std::to_string(nbrs.size());
            playerSel.lastFeedback = statusText;
            playSfx(campaignClickSnd);
        } else if (lid == Level4_1::LEVEL_ID) {
            bool duplicate = playerSel.containsVertex(hitV);
            bool prereqsMet = true;
            const int eCount = activeGraph.getEdgeCount();
            for (int ei = 0; ei < eCount; ++ei) {
                const Edge* ep = activeGraph.getEdge(ei);
                if (ep && ep->directed && ep->to == hitV && !playerSel.containsVertex(ep->from)) {
                    prereqsMet = false;
                    break;
                }
            }
            if (playerSel.vertexCount < PlayerSelection::MAX_SEL) {
                playerSel.vertices[playerSel.vertexCount++] = hitV;
            }
            if (duplicate || !prereqsMet) {
                scoreManager.recordMistake();
                playerSel.hadWrongClick = true;
                if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                    activeVisuals.vertexStates[hitV] = VS_REJECTED;
                }
                statusText = duplicate
                    ? ("WRONG: Vertex " + std::to_string(hitV) + " was already scheduled.")
                    : ("WRONG: Vertex " + std::to_string(hitV) + " has unsatisfied prerequisite dependencies!");
                playerSel.lastFeedback = statusText;
                playSfx(levelFailSnd);
            } else {
                if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                    activeVisuals.vertexStates[hitV] = VS_ACCEPTED;
                }
                statusText = "Scheduled task vertex " + std::to_string(hitV) +
                             " (" + std::to_string(playerSel.vertexCount) + "/" +
                             std::to_string(activeGraph.getVertexCount()) + ").";
                playerSel.lastFeedback = statusText;
                playSfx(campaignClickSnd);
            }
        } else {
            // Levels 1.2 (BFS/DFS), 2.1 (Dijkstra), 2.2 (Bellman-Ford)
            if (playerSel.vertexCount < PlayerSelection::MAX_SEL) {
                playerSel.vertices[playerSel.vertexCount++] = hitV;
            }
            ValidationResult stepRes = validator.validateStep(activeGraph, hitV);
            if (stepRes.valid) {
                if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                    activeVisuals.vertexStates[hitV] = VS_ACCEPTED;
                }
                if ((lid == Level2_1::LEVEL_ID || lid == Level2_2::LEVEL_ID) && playerSel.vertexCount >= 2) {
                    int prevV = playerSel.vertices[playerSel.vertexCount - 2];
                    int eid = findEdgeBetween(activeGraph, prevV, hitV);
                    if (eid >= 0 && activeVisuals.edgeStates && eid < activeVisuals.edgeCount) {
                        activeVisuals.edgeStates[eid] = VS_ACCEPTED;
                    }
                }
                statusText = stepRes.message;
                playerSel.lastFeedback = statusText;
                playSfx(campaignClickSnd);
            } else {
                scoreManager.recordMistake();
                playerSel.hadWrongClick = true;
                if (activeVisuals.vertexStates && hitV < activeVisuals.vertexCount) {
                    activeVisuals.vertexStates[hitV] = VS_REJECTED;
                }
                statusText = "WRONG: " + stepRes.message;
                playerSel.lastFeedback = statusText;
                playSfx(levelFailSnd);
            }
        }
    };

    // Shared frame renderer (used by both live window loop and headless screenshot capture)
    auto renderFrame = [&](sf::RenderTarget& target, float mx, float my) {
        const float W = static_cast<float>(WIN_W);
        const float H = static_cast<float>(WIN_H);

        auto drawVaultMenuBg = [&]() {
            if (vaultBgSprite.has_value()) {
                target.draw(*vaultBgSprite);
            }
        };

        auto drawMissionBg = [&]() {
            if (missionBgSprite.has_value()) {
                target.draw(*missionBgSprite);
            } else if (vaultBgSprite.has_value()) {
                target.draw(*vaultBgSprite);
            }
        };

        target.clear(sf::Color::Black);
        {
            sf::RectangleShape canvasBg({W, H});
            canvasBg.setPosition({0.f, 0.f});
            canvasBg.setFillColor(sf::Color(7, 13, 11));
            target.draw(canvasBg);
        }

        // =====================================================================
        // 1. MAIN MENU (exact match to D1 src/run/run_render.inc SCREEN_MAIN_MENU)
        // =====================================================================
        if (currentScreen == SCREEN_MAIN_MENU) {
            if (vaultBgSprite.has_value()) {
                target.draw(*vaultBgSprite);
            }

            const sf::Color menuBright(0, 255, 65);

            // Thin green border rectangle around entire screen
            sf::RectangleShape screenBorder({W - 32.f, H - 32.f});
            screenBorder.setPosition({16.f, 16.f});
            screenBorder.setFillColor(sf::Color::Transparent);
            screenBorder.setOutlineColor(sf::Color(0, 255, 65, 110));
            screenBorder.setOutlineThickness(1.f);
            target.draw(screenBorder);

            // Top-left title: "ESCAPE" (#00FF41) + "NETWORK" (#FFFFFF)
            // Scaled proportionally to D1's 64pt on 1600x900 (64 * 1280 / 1600 = 51.2 -> 52pt)
            // so rendered size matches D1's "VAULT HEIST" without overflowing on the right.
            const unsigned int titleSize = 52;
            const float titleX = 80.f;
            const float titleY = 86.f;
            const float escapeAdv = measureAdvanceWidth(menuFont, "ESCAPE ", titleSize, true);

            sf::Text titleWord1(menuFont, "ESCAPE", titleSize);
            titleWord1.setStyle(sf::Text::Bold);
            titleWord1.setFillColor(menuBright);
            titleWord1.setPosition({titleX, titleY});
            target.draw(titleWord1);

            sf::Text titleWord2(menuFont, "NETWORK", titleSize);
            titleWord2.setStyle(sf::Text::Bold);
            titleWord2.setFillColor(sf::Color::White);
            titleWord2.setPosition({titleX + escapeAdv, titleY});
            target.draw(titleWord2);

            // Subtle accent line under title
            const float totalTitleW = escapeAdv + measureAdvanceWidth(menuFont, "NETWORK", titleSize, true);
            sf::RectangleShape titleLine({totalTitleW, 1.5f});
            titleLine.setPosition({titleX, titleY + 72.f});
            titleLine.setFillColor(sf::Color(0, 255, 65, 160));
            target.draw(titleLine);

            // Subtitle below title
            sf::Text sub(menuFont, "VAULT HEIST  .  5 ACTS  .  10 MISSIONS", 15);
            sub.setFillColor(sf::Color(255, 210, 40));
            sub.setPosition({titleX, titleY + 86.f});
            target.draw(sub);

            // Top-right corner: "SECURE SYSTEM ▪"
            const float ssW = measureAdvanceWidth(menuFont, "SECURE SYSTEM", 14, false);
            sf::Text ssTxt(menuFont, "SECURE SYSTEM", 14);
            ssTxt.setFillColor(sf::Color::White);
            ssTxt.setPosition({W - 62.f - ssW, 34.f});
            target.draw(ssTxt);

            sf::RectangleShape topSq({10.f, 10.f});
            topSq.setPosition({W - 46.f, 37.f});
            topSq.setFillColor(menuBright);
            target.draw(topSq);

            // Left-aligned plain-list menu (x = 128, starting y = 300, spacing 70px, size 24)
            for (int i = 0; i < MENU_ITEM_COUNT; ++i) {
                const float itemY = 300.f + static_cast<float>(i) * 70.f;
                const bool sel = (i == menuSelectedIdx);
                if (sel) {
                    sf::Text marker(menuFont, ">", 24);
                    marker.setStyle(sf::Text::Bold);
                    marker.setFillColor(menuBright);
                    marker.setPosition({96.f, itemY});
                    target.draw(marker);

                    sf::Text itemTxt(menuFont, menuItems[i], 24);
                    itemTxt.setStyle(sf::Text::Bold);
                    itemTxt.setFillColor(menuBright);
                    itemTxt.setPosition({128.f, itemY});
                    target.draw(itemTxt);

                    sf::RectangleShape itemUnderline({360.f, 2.f});
                    itemUnderline.setPosition({128.f, itemY + 36.f});
                    itemUnderline.setFillColor(menuBright);
                    target.draw(itemUnderline);
                } else {
                    sf::Text itemTxt(menuFont, menuItems[i], 24);
                    itemTxt.setFillColor(sf::Color::White);
                    itemTxt.setPosition({128.f, itemY});
                    target.draw(itemTxt);
                }
            }

            // Bottom full-width thin green line (height 1px, #00FF41)
            sf::RectangleShape bottomLine({W - 32.f, 1.f});
            bottomLine.setPosition({16.f, H - 64.f});
            bottomLine.setFillColor(menuBright);
            target.draw(bottomLine);

            // Bottom-left and bottom-right small green squares
            sf::RectangleShape blSq({10.f, 10.f});
            blSq.setPosition({32.f, H - 44.f});
            blSq.setFillColor(menuBright);
            target.draw(blSq);

            sf::RectangleShape brSq({10.f, 10.f});
            brSq.setPosition({W - 42.f, H - 44.f});
            brSq.setFillColor(menuBright);
            target.draw(brSq);

            // Bottom-left version text
            sf::Text verTxt(menuFont, "v1.0.0", 14);
            verTxt.setFillColor(sf::Color::White);
            verTxt.setPosition({58.f, H - 48.f});
            target.draw(verTxt);
        }

        // =====================================================================
        // 2. INSTRUCTIONS (D1 vault_door_bg + dark/green corner-accented panel)
        // =====================================================================
        else if (currentScreen == SCREEN_INSTRUCTIONS) {
            drawVaultMenuBg();
            Renderer::drawScreenChrome(target, menuFont, W, H,
                                       "MISSION BRIEFING",
                                       "PRESS [ESC] TO RETURN");

            Renderer::drawPanel(target, 100.f, 68.f, 1080.f, 560.f,
                                d1PanelFill(), d1Green(), 1.5f, true, 14.f, 3.f);

            sf::Text hdr(menuFont, "MISSION BRIEFING & CONTROLS", 26);
            hdr.setStyle(sf::Text::Bold);
            hdr.setFillColor(d1Green());
            hdr.setPosition({140.f, 94.f});
            target.draw(hdr);

            sf::RectangleShape div({1000.f, 1.5f});
            div.setPosition({140.f, 136.f});
            div.setFillColor(sf::Color(0, 255, 65, 140));
            target.draw(div);

            // Section 1: Campaign Overview
            sf::Text s1Hdr(menuFont, "CAMPAIGN OVERVIEW", 15);
            s1Hdr.setStyle(sf::Text::Bold);
            s1Hdr.setFillColor(d1Gold());
            s1Hdr.setPosition({140.f, 152.f});
            target.draw(s1Hdr);

            sf::Text s1Body(bodyFont,
                "Complete 5 Acts (10 missions) across the Escape Network - from graph reconnaissance in Act 1 to\n"
                "shortest paths, spanning trees, scheduling, and maximum flow in Act 5. Select any node on the Campaign Map to deploy.",
                15);
            s1Body.setFillColor(d1TextBody());
            s1Body.setPosition({140.f, 176.f});
            s1Body.setLineSpacing(1.38f);
            target.draw(s1Body);

            // Section 2: Controls
            sf::Text s2Hdr(menuFont, "MISSION CONTROLS", 15);
            s2Hdr.setStyle(sf::Text::Bold);
            s2Hdr.setFillColor(d1Gold());
            s2Hdr.setPosition({140.f, 232.f});
            target.draw(s2Hdr);

            const char* ctrlKeys[4] = {
                "Run [R]",
                "Step [Space / S]",
                "Restart [Backspace]",
                "Other Keys"
            };
            const char* ctrlDescs[4] = {
                "Execute the mission algorithm to completion and open the validation debrief.",
                "Advance one step at a time; after the final step, press again (or click Submit [S]) to validate.",
                "Reset the current mission back to its initial state.",
                "Click Vertex (inspect degree & neighbors)  |  Hint [H]  |  Mode [T] (BFS/DFS on 1.2)  |  Back [Esc]"
            };
            for (int i = 0; i < 4; ++i) {
                float cy = 256.f + static_cast<float>(i) * 24.f;
                sf::Text kTxt(bodyFont, ctrlKeys[i], 14);
                kTxt.setStyle(sf::Text::Bold);
                kTxt.setFillColor(d1GreenSubtle());
                kTxt.setPosition({152.f, cy});
                target.draw(kTxt);

                sf::Text dTxt(bodyFont, ctrlDescs[i], 14);
                dTxt.setFillColor(d1TextBody());
                dTxt.setPosition({318.f, cy});
                target.draw(dTxt);
            }

            // Section 3: Visual-Cue Legend (exact Renderer VS_* colors + secondary cues)
            sf::Text s3Hdr(menuFont, "VISUAL-CUE LEGEND  (COLOR + SECONDARY CUE)", 15);
            s3Hdr.setStyle(sf::Text::Bold);
            s3Hdr.setFillColor(d1Gold());
            s3Hdr.setPosition({140.f, 362.f});
            target.draw(s3Hdr);

            struct LegendItem {
                const char* name;
                const char* desc;
                const char* badge;
                sf::Color fill;
                sf::Color outline;
                bool hasHalo;
            };
            const LegendItem legend[6] = {
                { "Unvisited", "Neutral grey, thin outline, no badge",          "",   sf::Color(32, 42, 46),  sf::Color(135, 155, 150), false },
                { "Current",   "Gold + outer halo ring + [*] badge (4px edge)", "*",  sf::Color(115, 86, 20), sf::Color(255, 210, 40),  true  },
                { "Frontier",  "Blue + [?] badge",                              "?",  sf::Color(28, 66, 120), sf::Color(80, 175, 250),  false },
                { "Visited",   "Teal + [~] badge",                              "~",  sf::Color(22, 84, 92),  sf::Color(70, 195, 200),  false },
                { "Accepted",  "Green + outer halo ring + [OK] badge (4px edge)","OK",sf::Color(14, 78, 36),  sf::Color(0, 255, 65),    true  },
                { "Rejected",  "Red + [X] badge",                               "X",  sf::Color(110, 32, 36), sf::Color(245, 85, 85),   false }
            };

            for (int i = 0; i < 6; ++i) {
                int col = i % 2;
                int row = i / 2;
                float lx = (col == 0) ? 160.f : 660.f;
                float ly = 402.f + static_cast<float>(row) * 42.f;
                const LegendItem& item = legend[i];

                if (item.hasHalo) {
                    sf::CircleShape halo(14.f);
                    halo.setOrigin({14.f, 14.f});
                    halo.setPosition({lx, ly});
                    halo.setFillColor(sf::Color::Transparent);
                    halo.setOutlineThickness(1.5f);
                    halo.setOutlineColor(item.outline);
                    target.draw(halo);
                }
                sf::CircleShape dot(10.f);
                dot.setOrigin({10.f, 10.f});
                dot.setPosition({lx, ly});
                dot.setFillColor(item.fill);
                dot.setOutlineThickness(item.badge[0] == '\0' ? 1.5f : 2.5f);
                dot.setOutlineColor(item.outline);
                target.draw(dot);

                if (item.badge[0] != '\0') {
                    sf::CircleShape bDot(6.5f);
                    bDot.setOrigin({6.5f, 6.5f});
                    bDot.setPosition({lx + 9.f, ly - 9.f});
                    bDot.setFillColor(item.outline);
                    target.draw(bDot);

                    sf::Text bTxt(bodyFont, item.badge, 8);
                    bTxt.setStyle(sf::Text::Bold);
                    bTxt.setFillColor(sf::Color(6, 14, 10));
                    auto bb = bTxt.getLocalBounds();
                    bTxt.setOrigin({bb.position.x + bb.size.x * 0.5f, bb.position.y + bb.size.y * 0.5f});
                    bTxt.setPosition({lx + 9.f, ly - 9.f});
                    target.draw(bTxt);
                }

                sf::Text nameTxt(menuFont, item.name, 13);
                nameTxt.setStyle(sf::Text::Bold);
                nameTxt.setFillColor(item.outline);
                nameTxt.setPosition({lx + 24.f, ly - 10.f});
                target.draw(nameTxt);

                sf::Text descTxt(bodyFont, item.desc, 13);
                descTxt.setFillColor(d1TextBody());
                descTxt.setPosition({lx + 116.f, ly - 9.f});
                target.draw(descTxt);
            }

            // Section 4: Scoring, Heat & Stars
            sf::RectangleShape s4Div({1000.f, 1.f});
            s4Div.setPosition({140.f, 526.f});
            s4Div.setFillColor(sf::Color(0, 255, 65, 90));
            target.draw(s4Div);

            sf::Text s4Hdr(menuFont, "HEAT, MISTAKES & STARS", 14);
            s4Hdr.setStyle(sf::Text::Bold);
            s4Hdr.setFillColor(d1Gold());
            s4Hdr.setPosition({140.f, 538.f});
            target.draw(s4Hdr);

            std::string s4Wrapped = wrapTextToWidth(
                bodyFont,
                "Heat budgets and mistake tracking apply only to route missions (2.1 Dijkstra, 2.2 Bellman-Ford); "
                "all other missions award stars based on validation correctness and mistake budget.",
                14, 990.f, false);
            sf::Text s4Body(bodyFont, s4Wrapped, 14);
            s4Body.setFillColor(d1TextBody());
            s4Body.setPosition({140.f, 562.f});
            s4Body.setLineSpacing(1.35f);
            target.draw(s4Body);

            Renderer::drawButton(target, menuFont, "Back to Menu [Esc]",
                                 W * 0.5f - 150.f, 650.f, 300.f, 48.f,
                                 Renderer::isInside(mx, my, W * 0.5f - 150.f, 650.f, 300.f, 48.f),
                                 d1BtnFill(), d1Green(), 15);
        }

        // =====================================================================
        // 3. SETTINGS SCREEN (Exact D1 SCREEN_SETTINGS layout & visual chrome)
        // =====================================================================
        else if (currentScreen == SCREEN_SETTINGS) {
            if (vaultBgSprite.has_value()) {
                target.draw(*vaultBgSprite);
            }
            const sf::Color setBright = d1Green();
            const sf::Color setDim = d1GreenDim();
            const sf::Color setSubtle = d1GreenSubtle();

            // Header matching D1 src/run/run_render.inc SCREEN_SETTINGS
            Renderer::drawText(target, &textCache, menuFont, "SYSTEM SETTINGS", 32, setBright,
                               46.f, 20.f, true, TEXT_ALIGN_LEFT);
            Renderer::drawText(target, &textCache, menuFont,
                               "Every setting below takes effect immediately across the interface.", 13,
                               sf::Color::White, 46.f, 62.f, false, TEXT_ALIGN_LEFT);

            sf::RectangleShape hdrLine({960.f, 1.f});
            hdrLine.setPosition({46.f, 90.f});
            hdrLine.setFillColor(sf::Color(0, 255, 65, 140));
            target.draw(hdrLine);

            // Centered dark/green panel with exact D1 8-rect corner accents
            Renderer::drawPanel(target, setPanelX, setPanelY, setPanelW, setPanelH,
                                sf::Color(6, 14, 10, 228), setBright, 1.5f, true, 14.f, 3.f);

            // Row 1 & 2: Read-only Display Resolution & Frame Rate Limit (gold, matching D1)
            const std::string resStr = "Display Resolution: " + std::to_string(curWinW) + " x " + std::to_string(curWinH);
            const std::string fpsLimStr = "Frame Rate Limit: " + std::to_string(targetFps) + " FPS";
            Renderer::drawText(target, &textCache, menuFont, resStr, 14, d1Gold(),
                               setRowX, setPanelY + 18.f, false, TEXT_ALIGN_LEFT);
            Renderer::drawText(target, &textCache, menuFont, fpsLimStr, 14, d1Gold(),
                               setRowX, setPanelY + 44.f, false, TEXT_ALIGN_LEFT);

            // Row 3: Master Volume Slider (writes to shared vault_settings.json)
            {
                const bool volHov = draggingVolume || Renderer::isInside(mx, my, setRowX, volBoxY, setRowW, volBoxH);
                sf::RectangleShape volBox({setRowW, volBoxH});
                volBox.setPosition({setRowX, volBoxY});
                volBox.setFillColor(volHov ? sf::Color(10, 38, 18, 235) : sf::Color(5, 16, 9, 220));
                volBox.setOutlineColor(volHov ? setBright : sf::Color(0, 255, 65, 160));
                volBox.setOutlineThickness(volHov ? 2.f : 1.f);
                target.draw(volBox);

                Renderer::drawText(target, &textCache, menuFont, "Master Volume", 14,
                                   volHov ? setBright : sf::Color(220, 245, 225),
                                   volSliderX, volBoxY + 10.f, volHov, TEXT_ALIGN_LEFT);
                Renderer::drawText(target, &textCache, menuFont, std::to_string(settings.volume) + "%", 14,
                                   d1Gold(), volSliderX + volSliderW, volBoxY + 10.f, true, TEXT_ALIGN_RIGHT);

                sf::RectangleShape track({volSliderW, volSliderH});
                track.setPosition({volSliderX, volSliderY});
                track.setFillColor(sf::Color(10, 20, 14));
                track.setOutlineColor(setDim);
                track.setOutlineThickness(1.f);
                target.draw(track);

                const float ratio = static_cast<float>(clampInt(settings.volume, 0, 100)) / 100.f;
                if (ratio > 0.f) {
                    sf::RectangleShape fill({volSliderW * ratio, volSliderH});
                    fill.setPosition({volSliderX, volSliderY});
                    fill.setFillColor(setBright);
                    target.draw(fill);
                }

                sf::RectangleShape thumb({14.f, 22.f});
                thumb.setPosition({volSliderX + volSliderW * ratio - 7.f, volSliderY - 6.f});
                thumb.setFillColor(d1Gold());
                thumb.setOutlineColor(sf::Color::White);
                thumb.setOutlineThickness(1.f);
                target.draw(thumb);
            }

            // Shared toggle row helper (exact D1 styling)
            auto drawSettingToggle = [&](const std::string& label, float by, bool active) {
                const bool hov = Renderer::isInside(mx, my, setRowX, by, setRowW, setRowH);
                sf::RectangleShape box({setRowW, setRowH});
                box.setPosition({setRowX, by});
                box.setFillColor(hov ? sf::Color(10, 38, 18, 235) : sf::Color(5, 16, 9, 220));
                box.setOutlineColor(hov ? setBright : (active ? sf::Color(0, 255, 65, 160) : setDim));
                box.setOutlineThickness(hov ? 2.f : 1.f);
                target.draw(box);
                Renderer::drawText(target, &textCache, menuFont, label, 14,
                                   hov ? setBright : (active ? sf::Color(220, 245, 225) : setSubtle),
                                   setRowX + setRowW * 0.5f, by + setRowH * 0.5f, hov, TEXT_ALIGN_CENTER);
            };

            // Row 4: Audio FX Feedback (mutes hover/click/menu SFX; BGM unaffected)
            drawSettingToggle(audioFxEnabled ? "Audio FX Feedback: ENABLED" : "Audio FX Feedback: DISABLED",
                              fxRowY, audioFxEnabled);

            // Row 5: Node Badges (per-mission degree / distance / component / in-deg / team badges)
            drawSettingToggle(showNodeBadges ? "Node Badges (deg / d / comp): VISIBLE" : "Node Badges (deg / d / comp): HIDDEN",
                              badgeRowY, showNodeBadges);

            // Row 6: Blueprint Grid Overlay (D1-style subtle green canvas grid on Level Play)
            drawSettingToggle(showBgGrid ? "Blueprint Grid Overlay: VISIBLE" : "Blueprint Grid Overlay: HIDDEN",
                              gridRowY, showBgGrid);

            // Row 7: Operation Animation Mode (AUTO-PLAY vs INSTANT Run)
            drawSettingToggle(autoPlayAnimation ? "Operation Animation Mode: AUTO-PLAY" : "Operation Animation Mode: INSTANT",
                              animRowY, autoPlayAnimation);

            // Row 8: Frame Rate Cap (60 / 120 FPS)
            drawSettingToggle("Frame Rate Cap: " + std::to_string(targetFps) + " FPS (Click to toggle 60/120)",
                              fpsRowY, true);

            // Row 9: Destructive Reset Progress (Campaign Save) with 2-click confirmation
            {
                const bool rHov = Renderer::isInside(mx, my, setRowX, resetRowY, setRowW, setRowH);
                sf::RectangleShape rBox({setRowW, setRowH});
                rBox.setPosition({setRowX, resetRowY});
                rBox.setFillColor(resetConfirmPending
                                      ? (rHov ? sf::Color(110, 22, 22, 240) : sf::Color(75, 14, 14, 230))
                                      : (rHov ? sf::Color(52, 16, 16, 235) : sf::Color(28, 10, 10, 220)));
                rBox.setOutlineColor(resetConfirmPending ? sf::Color(255, 80, 80)
                                                         : (rHov ? sf::Color(255, 120, 100) : sf::Color(180, 70, 70)));
                rBox.setOutlineThickness((rHov || resetConfirmPending) ? 2.f : 1.f);
                target.draw(rBox);

                const std::string rLabel = resetConfirmPending
                    ? "CONFIRM RESET PROGRESS? (Click again to wipe save)"
                    : "Reset Progress (Campaign Save)";
                Renderer::drawText(target, &textCache, menuFont, rLabel, 14,
                                   resetConfirmPending ? sf::Color(255, 220, 220)
                                                       : (rHov ? sf::Color(255, 190, 180) : sf::Color(230, 150, 140)),
                                   setRowX + setRowW * 0.5f, resetRowY + setRowH * 0.5f,
                                   rHov || resetConfirmPending, TEXT_ALIGN_CENTER);
            }

            if (!settingsNotice.empty()) {
                Renderer::drawText(target, &textCache, bodyFont, settingsNotice, 13, d1Gold(),
                                   setRowX + setRowW * 0.5f, setPanelY + 484.f, false, TEXT_ALIGN_CENTER);
            }

            // Bottom Return to Main Menu [ESC] button (exact D1 styling)
            {
                const bool retHov = Renderer::isInside(mx, my, setRetX, setRetY, setRetW, setRetH);
                sf::RectangleShape retBtn({setRetW, setRetH});
                retBtn.setPosition({setRetX, setRetY});
                retBtn.setFillColor(retHov ? sf::Color(12, 46, 20, 235) : sf::Color(6, 18, 10, 225));
                retBtn.setOutlineColor(setBright);
                retBtn.setOutlineThickness(retHov ? 2.f : 1.5f);
                target.draw(retBtn);
                Renderer::drawText(target, &textCache, menuFont, "Return to Main Menu [ESC]", 14,
                                   retHov ? sf::Color::White : sf::Color::Yellow,
                                   setRetX + setRetW * 0.5f, setRetY + setRetH * 0.5f, retHov, TEXT_ALIGN_CENTER);
            }
        }

        // =====================================================================
        // 4. CAMPAIGN MAP (Connected 2x5 Ladder Graph + Act Sidebar + Briefing)
        //    Uses pooled TextCache & precomputed strings/shapes for smooth 60 FPS.
        // =====================================================================
        else if (currentScreen == SCREEN_CAMPAIGN_MAP) {
            drawVaultMenuBg();
            Renderer::drawScreenChrome(target, menuFont, W, H,
                                       "CAMPAIGN MAP  |  5 ACTS, 10 MISSIONS",
                                       "HOVER NODE FOR BRIEFING  |  CLICK TO DEPLOY",
                                       false, &textCache);

            Renderer::drawSplitTitle(target, menuFont, "ESCAPE ", "NETWORK", 26, 44.f, 26.f, false, &textCache);

            Renderer::drawButton(target, menuFont, "Back to Menu [Esc]",
                                 1010.f, 24.f, 220.f, 38.f,
                                 Renderer::isInside(mx, my, 1010.f, 24.f, 220.f, 38.f),
                                 d1BtnFill(), d1Green(), 13, true, &textCache);

            sf::RectangleShape lineRect({W - 88.f, 1.f});
            lineRect.setPosition({44.f, 76.f});
            lineRect.setFillColor(sf::Color(0, 255, 65, 130));
            target.draw(lineRect);

            const int hoveredAct  = hitTestCampaignAct(mx, my);
            const int hoveredNode = hitTestCampaignNode(mx, my, CAMPAIGN_COUNT);

            // Left Sidebar: plain-text ACT 1..ACT 5 list (pooled text, zero per-frame shaping)
            for (int a = 0; a < 5; ++a) {
                const float rowY = CMAP_ROW_Y0 + static_cast<float>(a) * CMAP_ROW_STEP;
                const bool actHov = (hoveredAct == a);
                const bool actDim = (hoveredAct >= 0 && !actHov);

                if (actHov) {
                    Renderer::drawText(target, &textCache, menuFont, ">", 22, d1Green(),
                                       64.f, rowY - 14.f, true, TEXT_ALIGN_LEFT);
                    Renderer::drawText(target, &textCache, menuFont, cmapActHead[a], 22, d1Green(),
                                       92.f, rowY - 14.f, true, TEXT_ALIGN_LEFT);
                    lineRect.setSize({168.f, 2.f});
                    lineRect.setOrigin({0.f, 0.f});
                    lineRect.setPosition({92.f, rowY + 18.f});
                    lineRect.setFillColor(d1Green());
                    target.draw(lineRect);
                } else {
                    Renderer::drawText(target, &textCache, menuFont, cmapActHead[a], 22,
                                       actDim ? sf::Color(150, 165, 158) : sf::Color::White,
                                       92.f, rowY - 14.f, false, TEXT_ALIGN_LEFT);
                }
            }

            // Main Ladder-Graph Container Panel (translucent so vault_door_bg.png fills screen clearly like D1)
            Renderer::drawPanel(target, 320.f, 92.f, 916.f, 496.f,
                                sf::Color(4, 12, 8, 72), sf::Color(0, 255, 65, 130), 1.5f, true, 12.f, 2.5f);

            // 1) Vertical column edges (single reused rect, 2 continuous column lines)
            const sf::Color vCol = (hoveredAct >= 0) ? sf::Color(55, 76, 68) : sf::Color(92, 126, 112);
            lineRect.setSize({2.5f, CMAP_ROW_STEP * 4.f});
            lineRect.setOrigin({1.25f, 0.f});
            lineRect.setFillColor(vCol);
            for (int c = 0; c < 2; ++c) {
                lineRect.setPosition({CMAP_COL_X[c], CMAP_ROW_Y0});
                target.draw(lineRect);
            }

            // 2) Horizontal act edges: (1.1-1.2 .. 5.1-5.2)
            const float hLen = CMAP_COL_X[1] - CMAP_COL_X[0];
            for (int a = 0; a < 5; ++a) {
                const float rowY = CMAP_ROW_Y0 + static_cast<float>(a) * CMAP_ROW_STEP;
                const bool actLit = (hoveredAct == a);
                const bool nodeRowLit = (hoveredNode >= 0 && (hoveredNode / 2) == a);
                sf::Color hCol;
                float hThk = 2.5f;
                if (actLit) {
                    hCol = d1Green();
                    hThk = 4.5f;
                } else if (nodeRowLit) {
                    hCol = sf::Color(0, 215, 65, 195);
                    hThk = 3.2f;
                } else if (hoveredAct >= 0) {
                    hCol = sf::Color(60, 80, 72);
                } else {
                    hCol = sf::Color(118, 150, 136);
                }
                lineRect.setSize({hLen, hThk});
                lineRect.setOrigin({0.f, hThk * 0.5f});
                lineRect.setPosition({CMAP_COL_X[0], rowY});
                lineRect.setFillColor(hCol);
                target.draw(lineRect);
            }

            // 3) Mission nodes (reused CircleShapes + pooled TextCache)
            sf::CircleShape haloCircle(CMAP_NODE_R + 6.f, 24);
            haloCircle.setOrigin({CMAP_NODE_R + 6.f, CMAP_NODE_R + 6.f});
            haloCircle.setFillColor(sf::Color::Transparent);
            haloCircle.setOutlineThickness(2.f);

            sf::CircleShape nodeCircle(CMAP_NODE_R, 24);
            nodeCircle.setOrigin({CMAP_NODE_R, CMAP_NODE_R});

            sf::CircleShape okBadge(10.f, 16);
            okBadge.setOrigin({10.f, 10.f});

            for (int i = 0; i < CAMPAIGN_COUNT; ++i) {
                const CampaignEntry& entry = campaign[i];
                const int actIdx = i / 2;
                const int colIdx = i % 2;
                float nx = 0.f, ny = 0.f;
                getCampaignNodeCenter(i, nx, ny);

                const bool actLit   = (hoveredAct == actIdx);
                const bool nodeHov  = (hoveredNode == i);
                const bool lit      = actLit || nodeHov;
                const bool dimmed   = (hoveredAct >= 0 && !actLit);
                const bool done     = entry.completed;

                if (lit || (done && !dimmed)) {
                    haloCircle.setPosition({nx, ny});
                    haloCircle.setOutlineColor(lit ? d1Green() : d1Gold());
                    target.draw(haloCircle);
                }

                sf::Color fillCol    = sf::Color(12, 24, 18);
                sf::Color outlineCol = sf::Color(200, 224, 212);
                float outlineThk     = 2.2f;
                if (lit) {
                    fillCol    = sf::Color(12, 62, 28);
                    outlineCol = d1Green();
                    outlineThk = 3.5f;
                } else if (done) {
                    fillCol    = sf::Color(14, 48, 24);
                    outlineCol = dimmed ? sf::Color(140, 120, 45) : d1Gold();
                    outlineThk = 3.f;
                } else if (dimmed) {
                    fillCol    = sf::Color(14, 20, 18);
                    outlineCol = sf::Color(92, 110, 104);
                    outlineThk = 1.8f;
                }

                nodeCircle.setPosition({nx, ny});
                nodeCircle.setFillColor(fillCol);
                nodeCircle.setOutlineThickness(outlineThk);
                nodeCircle.setOutlineColor(outlineCol);
                target.draw(nodeCircle);

                // Mission code inside circle ("1.1" .. "5.2")
                sf::Color codeCol = sf::Color::White;
                if (lit) codeCol = d1Green();
                else if (done && !dimmed) codeCol = d1Gold();
                else if (dimmed) codeCol = sf::Color(145, 160, 155);
                Renderer::drawText(target, &textCache, menuFont, cmapCodeStr[i], 17, codeCol,
                                   nx, ny, true, TEXT_ALIGN_CENTER);

                if (done) {
                    const float bx = nx + CMAP_NODE_R - 4.f;
                    const float by = ny - CMAP_NODE_R + 4.f;
                    okBadge.setPosition({bx, by});
                    okBadge.setFillColor(dimmed ? sf::Color(140, 120, 45) : d1Gold());
                    target.draw(okBadge);
                    Renderer::drawText(target, &textCache, bodyFont, "OK", 9, sf::Color(6, 14, 10),
                                       bx, by, true, TEXT_ALIGN_CENTER);
                }

                // Side label (short title + completion status) using right/left align (zero measuring)
                const int stClamped = clampInt(entry.stars, 0, 3);
                const std::string& statusTag = done ? cmapDoneStatusStr[stClamped] : cmapReadyStatusStr;
                const sf::Color nameCol = lit ? d1Green() : (dimmed ? sf::Color(125, 140, 134) : sf::Color(225, 240, 232));
                const sf::Color statCol = done ? (dimmed ? sf::Color(140, 120, 45) : d1Gold())
                                               : (dimmed ? sf::Color(92, 112, 102) : d1GreenSubtle());

                if (colIdx == 0) {
                    const float rx = nx - CMAP_NODE_R - 14.f;
                    Renderer::drawText(target, &textCache, bodyFont, cmapShortTitle[i], 14, nameCol,
                                       rx, ny - 16.f, lit, TEXT_ALIGN_RIGHT);
                    Renderer::drawText(target, &textCache, bodyFont, statusTag, 12, statCol,
                                       rx, ny + 4.f, false, TEXT_ALIGN_RIGHT);
                } else {
                    const float lx = nx + CMAP_NODE_R + 14.f;
                    Renderer::drawText(target, &textCache, bodyFont, cmapShortTitle[i], 14, nameCol,
                                       lx, ny - 16.f, lit, TEXT_ALIGN_LEFT);
                    Renderer::drawText(target, &textCache, bodyFont, statusTag, 12, statCol,
                                       lx, ny + 4.f, false, TEXT_ALIGN_LEFT);
                }
            }

            // 4) Bottom Mission Description Box (precomputed wrapped strings + pooled TextCache)
            sf::Color descBorder = (hoveredNode >= 0)
                ? (campaign[hoveredNode].completed ? d1Gold() : d1Green())
                : (hoveredAct >= 0 ? d1Green() : sf::Color(0, 255, 65, 140));
            Renderer::drawPanel(target, 44.f, 604.f, 1192.f, 124.f,
                                d1PanelFill(), descBorder, 1.5f, true, 10.f, 2.5f);

            lineRect.setSize({1144.f, 1.f});
            lineRect.setOrigin({0.f, 0.f});

            if (hoveredNode >= 0) {
                const CampaignEntry& e = campaign[hoveredNode];
                const int stClamped = clampInt(e.stars, 0, 3);
                Renderer::drawText(target, &textCache, menuFont, cmapFullTitle[hoveredNode], 17, d1Green(),
                                   68.f, 618.f, true, TEXT_ALIGN_LEFT);
                Renderer::drawText(target, &textCache, bodyFont, cmapConceptLine[hoveredNode], 14, d1Gold(),
                                   68.f + cmapTitleW[hoveredNode], 621.f, false, TEXT_ALIGN_LEFT);
                Renderer::drawText(target, &textCache, menuFont,
                                   e.completed ? cmapDoneBadgeStr[stClamped] : cmapReadyBadgeStr, 12,
                                   e.completed ? d1Gold() : d1GreenSubtle(),
                                   1212.f, 622.f, true, TEXT_ALIGN_RIGHT);

                lineRect.setPosition({68.f, 648.f});
                lineRect.setFillColor(sf::Color(0, 255, 65, 95));
                target.draw(lineRect);

                Renderer::drawText(target, &textCache, bodyFont, cmapWrappedObj[hoveredNode], 15, d1TextBody(),
                                   68.f, 660.f, false, TEXT_ALIGN_LEFT, 1.35f);
            } else if (hoveredAct >= 0) {
                Renderer::drawText(target, &textCache, menuFont, cmapActHeaderSlash[hoveredAct], 17, d1Green(),
                                   68.f, 618.f, true, TEXT_ALIGN_LEFT);
                Renderer::drawText(target, &textCache, bodyFont, cmapActTheme[hoveredAct], 14, d1Gold(),
                                   68.f + cmapActHeaderW[hoveredAct], 621.f, false, TEXT_ALIGN_LEFT);

                lineRect.setPosition({68.f, 648.f});
                lineRect.setFillColor(sf::Color(0, 255, 65, 95));
                target.draw(lineRect);

                Renderer::drawText(target, &textCache, bodyFont, cmapActInfo[hoveredAct], 15, d1TextBody(),
                                   68.f, 660.f, false, TEXT_ALIGN_LEFT, 1.38f);
            } else {
                Renderer::drawText(target, &textCache, menuFont, "MISSION BRIEFING", 16, d1Gold(),
                                   68.f, 618.f, true, TEXT_ALIGN_LEFT);

                lineRect.setPosition({68.f, 646.f});
                lineRect.setFillColor(sf::Color(0, 255, 65, 80));
                target.draw(lineRect);

                Renderer::drawText(target, &textCache, bodyFont, cmapDefaultHintStr, 15, d1TextBody(),
                                   68.f, 658.f, false, TEXT_ALIGN_LEFT, 1.38f);
            }
        }

        // =====================================================================
        // 5. LEVEL PLAY (D1 mission_bg backdrop + Blueprint Grid + D1 panel chrome)
        // =====================================================================
        else if (currentScreen == SCREEN_LEVEL_PLAY) {
            // Draw D1-matching mission_bg.png (with top-left green spotlight + right vault door)
            drawMissionBg();

            const std::string& hdrStr = activeMeta.title;
            if (hdrStr != cachedLevelHdrStr) {
                cachedLevelHdrStr = hdrStr;
                cachedLevelHdrSize = 18;
                while (Renderer::measureTextWidth(menuFont, hdrStr, cachedLevelHdrSize, true) > 795.f &&
                       cachedLevelHdrSize > 11) {
                    --cachedLevelHdrSize;
                }
            }
            Renderer::drawText(target, &textCache, menuFont, hdrStr, cachedLevelHdrSize, d1Gold(),
                               40.f, 22.f, true, TEXT_ALIGN_LEFT);

            const std::string objLine = "Objective: " + activeMeta.objective;
            Renderer::drawText(target, &textCache, bodyFont, objLine, 13, d1TextBody(),
                               40.f, 56.f, false, TEXT_ALIGN_LEFT);

            Renderer::drawButton(target, menuFont, "Hint [H]", 860.f, 22.f, 180.f, 38.f,
                                 Renderer::isInside(mx, my, 860.f, 22.f, 180.f, 38.f),
                                 d1BtnFill(), d1Gold(), 13, true, &textCache);
            Renderer::drawButton(target, menuFont, "Campaign Map [Esc]", 1060.f, 22.f, 185.f, 38.f,
                                 Renderer::isInside(mx, my, 1060.f, 22.f, 185.f, 38.f),
                                 d1BtnFill(), d1Green(), 12, true, &textCache);

            // Graph Canvas Panel (D1 opaque dark green-black fill; zero bleed when grid is HIDDEN)
            Renderer::drawPanel(target, 40.f, 104.f, 840.f, 526.f,
                                sf::Color(5, 13, 8, 250), sf::Color(0, 255, 65, 195), 1.5f, true, 12.f, 2.5f);
            if (showBgGrid) {
                renderer.drawCanvasGrid(target, 42.f, 106.f, 836.f, 522.f);
            }
            int hovV = renderer.hitTestVertex(activeGraph, mx, my, 40.f, 110.f);
            renderer.drawGraph(target, bodyFont, activeGraph, activeVisuals, 40.f, 110.f, hovV, &textCache, showNodeBadges);

            // State Panel (Right — D1 dark/green chrome + corner accents)
            Renderer::drawPanel(target, 900.f, 104.f, 345.f, 526.f,
                                d1PanelFill(), sf::Color(0, 255, 65, 195), 1.5f, true, 12.f, 2.5f);
            Renderer::drawText(target, &textCache, menuFont, "ALGORITHM STATE PANEL", 14, d1Green(),
                               920.f, 122.f, true, TEXT_ALIGN_LEFT);

            sf::RectangleShape spDiv({305.f, 1.f});
            spDiv.setPosition({920.f, 148.f});
            spDiv.setFillColor(sf::Color(0, 255, 65, 120));
            target.draw(spDiv);

            std::string stats = "Algorithm: " + sim.algorithmName +
                                "\nStep: " + std::to_string(sim.currentStep) + " / " + std::to_string(sim.stepCount) +
                                "\nVertices (V): " + std::to_string(activeGraph.getVertexCount()) +
                                "   Edges (E): " + std::to_string(activeGraph.getEdgeCount());
            if (sim.isRouteMission || scoreManager.getMistakeCount() > 0) {
                stats += "\nMistakes: " + std::to_string(scoreManager.getMistakeCount());
            }
            if (sim.isRouteMission) {
                stats += "\nHeat Budget: " + std::to_string(sim.heatCapacity);
            }
            if (playerSel.hasSelection) {
                stats += "\n\n[Your Selection]";
                if (playerSel.vertexCount > 0) {
                    stats += "\nVertices: " + joinInts(playerSel.vertices, playerSel.vertexCount, " -> ");
                }
                if (playerSel.edgeCount > 0) {
                    stats += "\nEdges: " + joinInts(playerSel.edges, playerSel.edgeCount, ", ");
                }
                if (activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == Level4_2::LEVEL_ID) {
                    int assigned = 0;
                    for (int i = 0; i < playerSel.colorCount; ++i) {
                        if (playerSel.colors[i] >= 0) ++assigned;
                    }
                    stats += "\nAssigned: " + std::to_string(assigned) + " / " + std::to_string(playerSel.colorCount);
                }
                stats += "\nPress [S] / Submit to validate";
            } else if (sim.currentStep > 0 && sim.currentStep <= sim.stepCount) {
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
            Renderer::drawText(target, &textCache, bodyFont, stats, 13, d1TextBody(),
                               920.f, 162.f, false, TEXT_ALIGN_LEFT, 1.42f);

            // Bottom Status & Action Controls Bar (D1 dark/green chrome + corner accents)
            Renderer::drawPanel(target, 40.f, 650.f, 1205.f, 120.f,
                                d1PanelFill(), sf::Color(0, 255, 65, 180), 1.5f, true, 10.f, 2.5f);
            Renderer::drawText(target, &textCache, bodyFont, statusText, 15,
                               playerSel.hadWrongClick && statusText.rfind("WRONG:", 0) == 0 ? d1Red() : d1Gold(),
                               62.f, 672.f, false, TEXT_ALIGN_LEFT);

            Renderer::drawText(target, &textCache, bodyFont,
                               "[R] Run  |  [Space/S] Step/Submit  |  [Backspace] Restart  |  [H] Hint  |  [Esc] Map",
                               13, d1GreenSubtle(), 62.f, 722.f, false, TEXT_ALIGN_LEFT);

            std::string runLabel = autoRunning ? "Running..." : "Run [R]";
            Renderer::drawButton(target, menuFont, runLabel, 900.f, 668.f, 105.f, 42.f,
                                 autoRunning || Renderer::isInside(mx, my, 900.f, 668.f, 105.f, 42.f),
                                 sf::Color(10, 52, 22, 235), d1Green(), 12, true, &textCache);
            std::string stepLabel = (playerSel.hasSelection || (sim.stepCount > 0 && sim.currentStep >= sim.stepCount))
                ? "Submit [S]" : "Step [S]";
            Renderer::drawButton(target, menuFont, stepLabel, 1018.f, 668.f, 105.f, 42.f,
                                 Renderer::isInside(mx, my, 1018.f, 668.f, 105.f, 42.f),
                                 sf::Color(8, 34, 48, 235), sf::Color(56, 189, 248), 12, true, &textCache);
            Renderer::drawButton(target, menuFont, "Restart", 1136.f, 668.f, 105.f, 42.f,
                                 Renderer::isInside(mx, my, 1136.f, 668.f, 105.f, 42.f),
                                 sf::Color(48, 14, 16, 235), d1Red(), 12, true, &textCache);
            if (activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == 12) {
                std::string modeLabel = level12DfsMode ? "Mode: DFS [T]" : "Mode: BFS [T]";
                Renderer::drawButton(target, menuFont, modeLabel, 900.f, 718.f, 223.f, 36.f,
                                     Renderer::isInside(mx, my, 900.f, 718.f, 223.f, 36.f),
                                     d1BtnFill(), d1Green(), 12, true, &textCache);
            }
        }

        // =====================================================================
        // 6. RESULT VIEW (D1 dark/green panel chrome + corner accents)
        // =====================================================================
        else if (currentScreen == SCREEN_RESULT) {
            drawVaultMenuBg();
            Renderer::drawScreenChrome(target, menuFont, W, H,
                                       "MISSION DEBRIEF",
                                       "[R] RETRY  |  [ESC] CAMPAIGN MAP");

            const sf::Color accent = sim.validOutcome ? d1Green() : d1Red();
            Renderer::drawPanel(target, 210.f, 96.f, 860.f, 560.f,
                                d1PanelFill(), accent, 2.f, true, 14.f, 3.f);

            sf::Text rHdr(menuFont, sim.validOutcome ? "MISSION ACCOMPLISHED" : "MISSION FAILED", 32);
            rHdr.setStyle(sf::Text::Bold);
            rHdr.setFillColor(accent);
            auto rb = rHdr.getLocalBounds();
            rHdr.setOrigin({rb.position.x + rb.size.x * 0.5f, rb.position.y});
            rHdr.setPosition({W * 0.5f, 134.f});
            target.draw(rHdr);

            sf::Text mName(menuFont, activeMeta.title + "  (" + sim.algorithmName + ")", 16);
            mName.setFillColor(sf::Color::White);
            auto mb = mName.getLocalBounds();
            mName.setOrigin({mb.position.x + mb.size.x * 0.5f, mb.position.y});
            mName.setPosition({W * 0.5f, 192.f});
            target.draw(mName);

            std::string starStr = "Stars Earned: ";
            for (int i = 0; i < 3; ++i) starStr += (i < sim.earnedStars) ? " * " : " . ";
            starStr += " (" + std::to_string(sim.earnedStars) + " / 3)";
            sf::Text stAward(menuFont, starStr, 24);
            stAward.setStyle(sf::Text::Bold);
            stAward.setFillColor(d1Gold());
            auto sab = stAward.getLocalBounds();
            stAward.setOrigin({sab.position.x + sab.size.x * 0.5f, sab.position.y});
            stAward.setPosition({W * 0.5f, 248.f});
            target.draw(stAward);

            sf::RectangleShape rDiv({760.f, 1.f});
            rDiv.setPosition({260.f, 302.f});
            rDiv.setFillColor(sf::Color(accent.r, accent.g, accent.b, 130));
            target.draw(rDiv);

            std::string details =
                "Reference Answer:\n  " + sim.referenceSummary + "\n\n"
                "Validation & Explanation:\n  " + sim.explanation;
            if (sim.isRouteMission) {
                details += "\n\nMistakes: " + std::to_string(scoreManager.getMistakeCount()) +
                           "   |   Heat Budget: " + std::to_string(sim.heatCapacity);
            }
            sf::Text detTxt(bodyFont, details, 16);
            detTxt.setFillColor(d1TextBody());
            detTxt.setPosition({260.f, 326.f});
            detTxt.setLineSpacing(1.45f);
            target.draw(detTxt);

            Renderer::drawButton(target, menuFont, "Retry Mission [R]",
                                 W * 0.5f - 235.f, 566.f, 215.f, 48.f,
                                 Renderer::isInside(mx, my, W * 0.5f - 235.f, 566.f, 215.f, 48.f),
                                 d1BtnFill(), d1Gold(), 14);
            Renderer::drawButton(target, menuFont, "Campaign Map [Esc]",
                                 W * 0.5f + 20.f, 566.f, 215.f, 48.f,
                                 Renderer::isInside(mx, my, W * 0.5f + 20.f, 566.f, 215.f, 48.f),
                                 sf::Color(10, 48, 22, 235), d1Green(), 14, true, &textCache);
        }

        // Top-right FPS counter on every screen (matching D1 src/run/run_render.inc)
        if (!captureEvidence && !profileFps) {
            Renderer::drawText(target, &textCache, bodyFont, liveFpsStr, 11,
                               sf::Color(150, 175, 162), W - 70.f, 2.f, false, TEXT_ALIGN_LEFT);
        }
    };

    // =========================================================================
    // HEADLESS CAPTURE & PROFILING MODES (--profile-fps / --capture-evidence / --capture-menus)
    // =========================================================================
    if (headlessMode) {
        sf::RenderTexture rt({WIN_W, WIN_H});
        auto saveRtAt = [&](const std::filesystem::path& outPath, float simMx, float simMy) -> bool {
            std::filesystem::create_directories(outPath.parent_path());
            renderFrame(rt, simMx, simMy);
            rt.display();
            sf::Image img = rt.getTexture().copyToImage();
            return img.saveToFile(outPath.string());
        };
        auto saveRt = [&](const std::filesystem::path& outPath) -> bool {
            return saveRtAt(outPath, -1.f, -1.f);
        };

        if (profileFps) {
            auto benchScene = [&](const char* name, float simMx, float simMy) {
                // Warm up cache (2 frames)
                for (int i = 0; i < 2; ++i) {
                    renderFrame(rt, simMx, simMy);
                    rt.display();
                }
                const int N = 120;
                sf::Clock clk;
                for (int i = 0; i < N; ++i) {
                    renderFrame(rt, simMx, simMy);
                    rt.display();
                }
                double ms = static_cast<double>(clk.getElapsedTime().asMicroseconds()) / 1000.0;
                double perFrame = ms / static_cast<double>(N);
                double fps = (perFrame > 0.001) ? (1000.0 / perFrame) : 9999.0;
                std::cout << "[PROFILE] " << name << ": "
                          << perFrame << " ms/frame (~" << static_cast<int>(fps + 0.5) << " FPS)\n";
            };
            currentScreen = SCREEN_MAIN_MENU;
            benchScene("Main Menu", -1.f, -1.f);
            currentScreen = SCREEN_CAMPAIGN_MAP;
            benchScene("Campaign Map (idle)", -1.f, -1.f);
            campaign[0].completed = true;
            campaign[0].stars = 3;
            float n21x = 0.f, n21y = 0.f;
            getCampaignNodeCenter(2, n21x, n21y);
            benchScene("Campaign Map (hover node 2.1)", n21x, n21y);
            benchScene("Campaign Map (hover ACT 2)", CMAP_ACT_X + 60.f, CMAP_ROW_Y0 + CMAP_ROW_STEP);
            campaign[0].completed = false;
            campaign[0].stars = 0;
            openMission(2);
            benchScene("Level Play (2.1 Dijkstra)", -1.f, -1.f);
        }

        if (!captureMenusDir.empty()) {
            std::filesystem::path dir(captureMenusDir);
            liveFpsStr = "FPS: 60";
            currentScreen = SCREEN_MAIN_MENU;    saveRt(dir / "main_menu.png");
            currentScreen = SCREEN_CAMPAIGN_MAP; saveRt(dir / "campaign_map.png");
            // Hover ACT 2 in left sidebar
            saveRtAt(dir / "campaign_map_hover_act.png", CMAP_ACT_X + 60.f, CMAP_ROW_Y0 + CMAP_ROW_STEP);
            // Hover node 2.1 with node 1.1 shown as completed for visual inspection
            campaign[0].completed = true;
            campaign[0].stars = 3;
            float n21x = 0.f, n21y = 0.f;
            getCampaignNodeCenter(2, n21x, n21y);
            saveRtAt(dir / "campaign_map_hover_node.png", n21x, n21y);
            campaign[0].completed = false;
            campaign[0].stars = 0;
            currentScreen = SCREEN_INSTRUCTIONS; saveRt(dir / "instructions.png");
            currentScreen = SCREEN_SETTINGS;     saveRt(dir / "settings.png");
            openMission(2);
            showBgGrid = true;
            currentScreen = SCREEN_LEVEL_PLAY;   saveRt(dir / "level_play_grid_on.png");
            showBgGrid = false;
            saveRt(dir / "level_play_grid_off.png");
            showBgGrid = true;
            std::cout << "Captured menu screenshots to " << dir.string() << "\n";
        }

        if (captureEvidence) {
            struct EvidenceJob {
                int campaignIdx;
                bool useDfs;
                const char* relPrefix;
            };
            const EvidenceJob jobs[10] = {
                { 1, false, "escape_network/report/act1/bfs" },
                { 1, true,  "escape_network/report/act1/dfs" },
                { 2, false, "escape_network/report/act2/dijkstra" },
                { 3, false, "escape_network/report/act2/bellman_ford" },
                { 4, false, "escape_network/report/act3_1/kruskal" },
                { 5, false, "escape_network/report/act3_2/prim" },
                { 6, false, "escape_network/report/act4/kahn" },
                { 7, false, "escape_network/report/act4/bipartite" },
                { 8, false, "escape_network/report/act5/bridges_ap" },
                { 9, false, "escape_network/report/act5/edmonds_karp" }
            };

            int savedCount = 0;
            for (int j = 0; j < 10; ++j) {
                level12DfsMode = jobs[j].useDfs;
                if (!openMission(jobs[j].campaignIdx)) {
                    std::cerr << "Failed to open mission for " << jobs[j].relPrefix << "\n";
                    return 1;
                }
                const std::string base = (paths.repoRoot / jobs[j].relPrefix).string();

                // (a) initial
                if (saveRt(base + "_a_initial.png")) ++savedCount;

                // (b) intermediate
                int midSteps = (sim.stepCount > 1) ? (sim.stepCount / 2) : 1;
                for (int s = 0; s < midSteps && sim.currentStep < sim.stepCount; ++s) {
                    stepSimulation();
                }
                if (saveRt(base + "_b_intermediate.png")) ++savedCount;

                // (c) final (on SCREEN_LEVEL_PLAY at last step)
                while (sim.currentStep < sim.stepCount) {
                    stepSimulation();
                }
                currentScreen = SCREEN_LEVEL_PLAY;
                if (saveRt(base + "_c_final.png")) ++savedCount;

                // (d) validation (on SCREEN_RESULT)
                runToCompletion();
                if (saveRt(base + "_d_validation.png")) ++savedCount;
            }
            std::cout << "Captured " << savedCount << "/40 evidence screenshots.\n";
            if (savedCount != 40) return 1;
        }
        return 0;
    }

    // =========================================================================
    // INTERACTIVE WINDOW LOOP (Borderless Fullscreen + Aspect-Preserving Letterbox View)
    // =========================================================================
    const sf::VideoMode desktopMode = sf::VideoMode::getDesktopMode();
    sf::RenderWindow window(desktopMode, "Vault Heist: The Escape Network",
                            sf::Style::None, sf::State::Windowed);
    window.setPosition({0, 0});
    window.setFramerateLimit(static_cast<unsigned int>(targetFps));
    sf::View logicalView = makeLetterboxView(static_cast<float>(WIN_W), static_cast<float>(WIN_H),
                                             window.getSize().x, window.getSize().y);
    window.setView(logicalView);

    int lastHoverId = -1;
    int lastHoverScreen = currentScreen;
    sf::Clock frameClock;
    sf::Clock fpsReportClock;
    int fpsFrameAccum = 0;

    auto updateVolumeFromX = [&](float x) {
        float t = clampFloat((x - volSliderX) / volSliderW, 0.f, 1.f);
        int newVol = clampInt(static_cast<int>(t * 100.f + 0.5f), 0, 100);
        if (newVol != settings.volume) {
            settings.volume = newVol;
            applyAudioVolume(settings.volume);
            saveAppSettings(paths.settingsFile, settings);
        }
    };

    auto handleLeftClick = [&](float cx, float cy) {
        if (currentScreen == SCREEN_MAIN_MENU) {
            for (int i = 0; i < MENU_ITEM_COUNT; ++i) {
                float itemY = 300.f + static_cast<float>(i) * 70.f;
                if (Renderer::isInside(cx, cy, 90.f, itemY - 10.f, 430.f, 54.f)) {
                    menuSelectedIdx = i;
                    if (i == 0) {
                        playSfx(menuClickSnd);
                        currentScreen = SCREEN_CAMPAIGN_MAP;
                    } else if (i == 1) {
                        playSfx(menuClickSnd);
                        currentScreen = SCREEN_INSTRUCTIONS;
                    } else if (i == 2) {
                        playSfx(menuClickSnd);
                        resetConfirmPending = false;
                        settingsNotice = "";
                        currentScreen = SCREEN_SETTINGS;
                    } else if (i == 3) {
                        playSfx(escSnd);
                        window.close();
                    }
                    break;
                }
            }
        } else if (currentScreen == SCREEN_INSTRUCTIONS) {
            if (Renderer::isInside(cx, cy, static_cast<float>(WIN_W) * 0.5f - 150.f, 650.f, 300.f, 48.f)) {
                playSfx(escSnd);
                currentScreen = SCREEN_MAIN_MENU;
            }
        } else if (currentScreen == SCREEN_SETTINGS) {
            if (Renderer::isInside(cx, cy, setRowX, volBoxY, setRowW, volBoxH)) {
                draggingVolume = true;
                resetConfirmPending = false;
                settingsNotice = "";
                updateVolumeFromX(cx);
            } else if (Renderer::isInside(cx, cy, setRowX, fxRowY, setRowW, setRowH)) {
                audioFxEnabled = !audioFxEnabled;
                resetConfirmPending = false;
                settingsNotice = "";
                playSfx(menuClickSnd);
            } else if (Renderer::isInside(cx, cy, setRowX, badgeRowY, setRowW, setRowH)) {
                showNodeBadges = !showNodeBadges;
                resetConfirmPending = false;
                settingsNotice = "";
                playSfx(menuClickSnd);
            } else if (Renderer::isInside(cx, cy, setRowX, gridRowY, setRowW, setRowH)) {
                showBgGrid = !showBgGrid;
                resetConfirmPending = false;
                settingsNotice = "";
                playSfx(menuClickSnd);
            } else if (Renderer::isInside(cx, cy, setRowX, animRowY, setRowW, setRowH)) {
                autoPlayAnimation = !autoPlayAnimation;
                resetConfirmPending = false;
                settingsNotice = "";
                playSfx(menuClickSnd);
            } else if (Renderer::isInside(cx, cy, setRowX, fpsRowY, setRowW, setRowH)) {
                targetFps = (targetFps == 60) ? 120 : 60;
                window.setFramerateLimit(static_cast<unsigned int>(targetFps));
                resetConfirmPending = false;
                settingsNotice = "";
                playSfx(menuClickSnd);
            } else if (Renderer::isInside(cx, cy, setRowX, resetRowY, setRowW, setRowH)) {
                if (!resetConfirmPending) {
                    resetConfirmPending = true;
                    settingsNotice = "Click Reset Progress again to confirm wiping D2 campaign save.";
                    playSfx(menuClickSnd);
                } else {
                    resetConfirmPending = false;
                    for (int i = 0; i < CAMPAIGN_COUNT; ++i) {
                        campaign[i].completed = false;
                        campaign[i].stars = 0;
                    }
                    std::error_code ec;
                    std::filesystem::remove(paths.saveFile, ec);
                    persistCampaignProgress();
                    settingsNotice = "Campaign progress reset (escape_network_save.dat cleared).";
                    playSfx(escSnd);
                }
            } else if (Renderer::isInside(cx, cy, setRetX, setRetY, setRetW, setRetH)) {
                resetConfirmPending = false;
                settingsNotice = "";
                playSfx(escSnd);
                currentScreen = SCREEN_MAIN_MENU;
            }
        } else if (currentScreen == SCREEN_CAMPAIGN_MAP) {
            if (Renderer::isInside(cx, cy, 1010.f, 24.f, 220.f, 38.f)) {
                playSfx(escSnd);
                currentScreen = SCREEN_MAIN_MENU;
            } else {
                int clickedNode = hitTestCampaignNode(cx, cy, CAMPAIGN_COUNT);
                if (clickedNode >= 0) {
                    openMission(clickedNode);
                }
            }
        } else if (currentScreen == SCREEN_LEVEL_PLAY) {
            if (Renderer::isInside(cx, cy, 1060.f, 22.f, 185.f, 38.f)) {
                autoRunning = false;
                autoRunFinishPending = false;
                playSfx(escSnd);
                currentScreen = SCREEN_CAMPAIGN_MAP;
            } else if (Renderer::isInside(cx, cy, 900.f, 668.f, 105.f, 42.f)) {
                triggerRunAction();
            } else if (Renderer::isInside(cx, cy, 1018.f, 668.f, 105.f, 42.f)) {
                autoRunning = false;
                autoRunFinishPending = false;
                if (playerSel.hasSelection) {
                    finishMission();
                } else {
                    playSfx(campaignClickSnd);
                    stepSimulation();
                }
            } else if (Renderer::isInside(cx, cy, 1136.f, 668.f, 105.f, 42.f)) {
                openMission(activeCampaignIdx);
            } else if (activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == 12 &&
                       Renderer::isInside(cx, cy, 900.f, 718.f, 223.f, 36.f)) {
                level12DfsMode = !level12DfsMode;
                openMission(activeCampaignIdx);
            } else if (Renderer::isInside(cx, cy, 860.f, 22.f, 180.f, 38.f) && !activeMeta.hints.empty()) {
                playSfx(campaignClickSnd);
                statusText = "Hint: " + activeMeta.hints[hintIdx % activeMeta.hints.size()];
                hintIdx++;
            } else {
                handleCanvasClick(cx, cy);
            }
        } else if (currentScreen == SCREEN_RESULT) {
            if (Renderer::isInside(cx, cy, static_cast<float>(WIN_W) * 0.5f - 235.f, 566.f, 215.f, 48.f)) {
                openMission(activeCampaignIdx);
            } else if (Renderer::isInside(cx, cy, static_cast<float>(WIN_W) * 0.5f + 20.f, 566.f, 215.f, 48.f)) {
                playSfx(escSnd);
                currentScreen = SCREEN_CAMPAIGN_MAP;
            }
        }
    };

    if (!verifyE2eDir.empty()) {
        std::filesystem::path dir(verifyE2eDir);
        std::filesystem::create_directories(dir);
        sf::Vector2u wsz = window.getSize();
        curWinW = wsz.x;
        curWinH = wsz.y;
        logicalView = makeLetterboxView(static_cast<float>(WIN_W), static_cast<float>(WIN_H), curWinW, curWinH);
        window.setView(logicalView);
        std::cout << "[E2E] Real window size: " << curWinW << "x" << curWinH << "\n";

        auto snapWin = [&](const std::string& name, sf::Image* outImg = nullptr) {
            window.setView(logicalView);
            renderFrame(window, -1.f, -1.f);
            window.display();
            sf::Texture tex(window.getSize());
            tex.update(window);
            sf::Image img = tex.copyToImage();
            if (!img.saveToFile((dir / name).string())) {
                std::cerr << "[E2E] Failed to save " << name << "\n";
            }
            if (outImg) *outImg = img;
            std::cout << "[E2E] Saved " << name << " (screen=" << currentScreen
                      << ", showBgGrid=" << (showBgGrid ? "true" : "false") << ")\n";
        };
        auto clickLogicalViaPixels = [&](float lx, float ly, const char* label) {
            sf::Vector2i phys = window.mapCoordsToPixel({lx, ly}, logicalView);
            sf::Vector2f mapped = window.mapPixelToCoords(phys, logicalView);
            std::cout << "[E2E] Click " << label << ": logical(" << lx << "," << ly
                      << ") -> phys(" << phys.x << "," << phys.y
                      << ") -> mapped(" << mapped.x << "," << mapped.y << ")\n";
            handleLeftClick(mapped.x, mapped.y);
        };

        // 1. Main Menu
        snapWin("01_live_main_menu.png");

        // 2. Click "3. SETTINGS"
        clickLogicalViaPixels(200.f, 445.f, "Settings menu item");
        snapWin("02_live_settings_on.png");

        // 3. Click "Blueprint Grid Overlay: VISIBLE" -> toggle OFF
        clickLogicalViaPixels(setRowX + setRowW * 0.5f, gridRowY + setRowH * 0.5f, "Blueprint Grid Overlay (OFF)");
        snapWin("03_live_settings_off.png");

        // 4. Return to Main Menu -> Campaign Map -> Mission 1.1
        clickLogicalViaPixels(setRetX + setRetW * 0.5f, setRetY + setRetH * 0.5f, "Return to Main Menu");
        clickLogicalViaPixels(200.f, 305.f, "Start Campaign");
        snapWin("04_live_campaign_map.png");
        float n11x = 0.f, n11y = 0.f;
        getCampaignNodeCenter(0, n11x, n11y);
        clickLogicalViaPixels(n11x, n11y, "Mission 1.1 node");
        sf::Image imgOff;
        snapWin("05_live_level1_1_grid_off.png", &imgOff);

        // 5. Return to Campaign Map -> Main Menu -> Settings -> toggle ON
        clickLogicalViaPixels(1150.f, 40.f, "Campaign Map [Esc] btn");
        clickLogicalViaPixels(1120.f, 42.f, "Back to Menu [Esc] btn");
        clickLogicalViaPixels(200.f, 445.f, "Settings menu item (2)");
        clickLogicalViaPixels(setRowX + setRowW * 0.5f, gridRowY + setRowH * 0.5f, "Blueprint Grid Overlay (ON)");
        snapWin("06_live_settings_back_on.png");

        // 6. Return -> Campaign Map -> Mission 1.1
        clickLogicalViaPixels(setRetX + setRetW * 0.5f, setRetY + setRetH * 0.5f, "Return to Main Menu (2)");
        clickLogicalViaPixels(200.f, 305.f, "Start Campaign (2)");
        clickLogicalViaPixels(n11x, n11y, "Mission 1.1 node (2)");
        sf::Image imgOn;
        snapWin("07_live_level1_1_grid_on.png", &imgOn);

        // Pixel diff inside graph canvas region
        sf::Vector2i cTL = window.mapCoordsToPixel({44.f, 108.f}, logicalView);
        sf::Vector2i cBR = window.mapCoordsToPixel({876.f, 626.f}, logicalView);
        int diffPixels = 0;
        for (int py = cTL.y; py < cBR.y; ++py) {
            for (int px = cTL.x; px < cBR.x; ++px) {
                sf::Color a = imgOff.getPixel({static_cast<unsigned int>(px), static_cast<unsigned int>(py)});
                sf::Color b = imgOn.getPixel({static_cast<unsigned int>(px), static_cast<unsigned int>(py)});
                if (a.r != b.r || a.g != b.g || a.b != b.b) ++diffPixels;
            }
        }
        std::cout << "[E2E] Canvas pixel diff between Grid OFF and Grid ON: " << diffPixels << " pixels\n";
        window.close();
        return (diffPixels > 1000) ? 0 : 1;
    }

    while (window.isOpen()) {
        sf::Vector2u curSz = window.getSize();
        if (curSz.x > 0 && curSz.y > 0 && (curSz.x != curWinW || curSz.y != curWinH)) {
            curWinW = curSz.x;
            curWinH = curSz.y;
            logicalView = makeLetterboxView(static_cast<float>(WIN_W), static_cast<float>(WIN_H), curWinW, curWinH);
        }
        window.setView(logicalView);

        float dt = frameClock.restart().asSeconds();
        fpsFrameAccum++;
        float fpsSec = fpsReportClock.getElapsedTime().asSeconds();
        if (fpsSec >= 0.25f) {
            int instFps = static_cast<int>(static_cast<float>(fpsFrameAccum) / fpsSec + 0.5f);
            liveFpsStr = "FPS: " + std::to_string(instFps);
            fpsFrameAccum = 0;
            fpsReportClock.restart();
        }
        if (dt > 0.1f) dt = 0.1f;

        if (currentScreen == SCREEN_LEVEL_PLAY && autoRunning) {
            autoRunAccum += dt;
            if (autoRunAccum >= AUTO_STEP_INTERVAL) {
                autoRunAccum -= AUTO_STEP_INTERVAL;
                if (autoRunFinishPending || sim.currentStep >= sim.stepCount) {
                    finishMission();
                } else {
                    applySimStepToVisuals(sim, sim.currentStep, activeVisuals);
                    if (activeCampaignIdx >= 0 && activeCampaignIdx < CAMPAIGN_COUNT) {
                        populateNodeBadges(campaign[activeCampaignIdx].levelId, activeGraph, activeVisuals, &playerSel);
                    }
                    statusText = "Running " + std::to_string(sim.currentStep + 1) + "/" +
                                 std::to_string(sim.stepCount) + ": " + sim.steps[sim.currentStep].label;
                    sim.currentStep++;
                    if (sim.currentStep >= sim.stepCount) {
                        autoRunFinishPending = true;
                    }
                    playSfx(campaignClickSnd);
                }
            }
        }

        sf::Vector2f mousePos = window.mapPixelToCoords(sf::Mouse::getPosition(window), logicalView);
        float mx = mousePos.x;
        float my = mousePos.y;

        if (draggingVolume && currentScreen == SCREEN_SETTINGS) {
            updateVolumeFromX(mx);
        }

        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) {
                window.close();
            }

            if (const auto* mm = event->getIf<sf::Event::MouseMoved>()) {
                if (currentScreen == SCREEN_MAIN_MENU) {
                    sf::Vector2f mp = window.mapPixelToCoords(mm->position, logicalView);
                    for (int i = 0; i < MENU_ITEM_COUNT; ++i) {
                        float itemY = 300.f + static_cast<float>(i) * 70.f;
                        if (Renderer::isInside(mp.x, mp.y, 90.f, itemY - 10.f, 430.f, 54.f)) {
                            menuSelectedIdx = i;
                            break;
                        }
                    }
                }
            }

            if (const auto* mr = event->getIf<sf::Event::MouseButtonReleased>()) {
                if (mr->button == sf::Mouse::Button::Left) {
                    draggingVolume = false;
                }
            }

            if (const auto* kp = event->getIf<sf::Event::KeyPressed>()) {
                if (kp->code == sf::Keyboard::Key::Escape) {
                    draggingVolume = false;
                    autoRunning = false;
                    autoRunFinishPending = false;
                    resetConfirmPending = false;
                    settingsNotice = "";
                    if (currentScreen == SCREEN_LEVEL_PLAY || currentScreen == SCREEN_RESULT) {
                        playSfx(escSnd);
                        currentScreen = SCREEN_CAMPAIGN_MAP;
                    } else if (currentScreen == SCREEN_CAMPAIGN_MAP ||
                               currentScreen == SCREEN_INSTRUCTIONS ||
                               currentScreen == SCREEN_SETTINGS) {
                        playSfx(escSnd);
                        currentScreen = SCREEN_MAIN_MENU;
                    } else {
                        window.close();
                    }
                } else if (currentScreen == SCREEN_MAIN_MENU) {
                    auto activateMenuIdx = [&](int idx) {
                        if (idx == 0) {
                            playSfx(menuClickSnd);
                            currentScreen = SCREEN_CAMPAIGN_MAP;
                        } else if (idx == 1) {
                            playSfx(menuClickSnd);
                            currentScreen = SCREEN_INSTRUCTIONS;
                        } else if (idx == 2) {
                            playSfx(menuClickSnd);
                            resetConfirmPending = false;
                            settingsNotice = "";
                            currentScreen = SCREEN_SETTINGS;
                        } else if (idx == 3) {
                            playSfx(escSnd);
                            window.close();
                        }
                    };
                    if (kp->code == sf::Keyboard::Key::Up || kp->code == sf::Keyboard::Key::W) {
                        menuSelectedIdx = (menuSelectedIdx + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
                        playSfx(menuClickSnd);
                    } else if (kp->code == sf::Keyboard::Key::Down || kp->code == sf::Keyboard::Key::S) {
                        menuSelectedIdx = (menuSelectedIdx + 1) % MENU_ITEM_COUNT;
                        playSfx(menuClickSnd);
                    } else if (kp->code == sf::Keyboard::Key::Enter || kp->code == sf::Keyboard::Key::Space) {
                        activateMenuIdx(menuSelectedIdx);
                    } else if (kp->code == sf::Keyboard::Key::Num1) { menuSelectedIdx = 0; activateMenuIdx(0); }
                    else if (kp->code == sf::Keyboard::Key::Num2) { menuSelectedIdx = 1; activateMenuIdx(1); }
                    else if (kp->code == sf::Keyboard::Key::Num3) { menuSelectedIdx = 2; activateMenuIdx(2); }
                    else if (kp->code == sf::Keyboard::Key::Num4) { menuSelectedIdx = 3; activateMenuIdx(3); }
                } else if (currentScreen == SCREEN_SETTINGS) {
                    if (kp->code == sf::Keyboard::Key::Left) {
                        settings.volume = clampInt(settings.volume - 5, 0, 100);
                        applyAudioVolume(settings.volume);
                        saveAppSettings(paths.settingsFile, settings);
                    } else if (kp->code == sf::Keyboard::Key::Right) {
                        settings.volume = clampInt(settings.volume + 5, 0, 100);
                        applyAudioVolume(settings.volume);
                        saveAppSettings(paths.settingsFile, settings);
                    }
                } else if (currentScreen == SCREEN_LEVEL_PLAY) {
                    if (kp->code == sf::Keyboard::Key::R) {
                        triggerRunAction();
                    } else if (kp->code == sf::Keyboard::Key::Space || kp->code == sf::Keyboard::Key::S) {
                        autoRunning = false;
                        autoRunFinishPending = false;
                        if (playerSel.hasSelection) {
                            finishMission();
                        } else {
                            playSfx(campaignClickSnd);
                            stepSimulation();
                        }
                    } else if (kp->code == sf::Keyboard::Key::Backspace) {
                        openMission(activeCampaignIdx);
                    } else if (kp->code == sf::Keyboard::Key::T && activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == 12) {
                        level12DfsMode = !level12DfsMode;
                        openMission(activeCampaignIdx);
                    } else if (kp->code == sf::Keyboard::Key::H && !activeMeta.hints.empty()) {
                        playSfx(campaignClickSnd);
                        statusText = "Hint: " + activeMeta.hints[hintIdx % activeMeta.hints.size()];
                        hintIdx++;
                    }
                } else if (currentScreen == SCREEN_RESULT) {
                    if (kp->code == sf::Keyboard::Key::R) openMission(activeCampaignIdx);
                }
            }

            if (const auto* mc = event->getIf<sf::Event::MouseButtonPressed>()) {
                if (mc->button != sf::Mouse::Button::Left) continue;
                sf::Vector2f clickPos = window.mapPixelToCoords(mc->position, logicalView);
                handleLeftClick(clickPos.x, clickPos.y);
            }
        }

        // Hover SFX tracking (exact same behavior as D1 menus)
        int curHoverId = -1;
        if (currentScreen == SCREEN_MAIN_MENU) {
            for (int i = 0; i < MENU_ITEM_COUNT; ++i) {
                float itemY = 300.f + static_cast<float>(i) * 70.f;
                if (Renderer::isInside(mx, my, 90.f, itemY - 10.f, 430.f, 54.f)) {
                    curHoverId = i;
                    break;
                }
            }
        } else if (currentScreen == SCREEN_INSTRUCTIONS) {
            if (Renderer::isInside(mx, my, static_cast<float>(WIN_W) * 0.5f - 150.f, 650.f, 300.f, 48.f)) {
                curHoverId = 0;
            }
        } else if (currentScreen == SCREEN_SETTINGS) {
            if (Renderer::isInside(mx, my, setRowX, volBoxY, setRowW, volBoxH)) curHoverId = 0;
            else if (Renderer::isInside(mx, my, setRowX, fxRowY, setRowW, setRowH)) curHoverId = 1;
            else if (Renderer::isInside(mx, my, setRowX, badgeRowY, setRowW, setRowH)) curHoverId = 2;
            else if (Renderer::isInside(mx, my, setRowX, gridRowY, setRowW, setRowH)) curHoverId = 3;
            else if (Renderer::isInside(mx, my, setRowX, animRowY, setRowW, setRowH)) curHoverId = 4;
            else if (Renderer::isInside(mx, my, setRowX, fpsRowY, setRowW, setRowH)) curHoverId = 5;
            else if (Renderer::isInside(mx, my, setRowX, resetRowY, setRowW, setRowH)) curHoverId = 6;
            else if (Renderer::isInside(mx, my, setRetX, setRetY, setRetW, setRetH)) curHoverId = 7;
        } else if (currentScreen == SCREEN_CAMPAIGN_MAP) {
            if (Renderer::isInside(mx, my, 1010.f, 24.f, 220.f, 38.f)) {
                curHoverId = 100;
            } else {
                int hovNode = hitTestCampaignNode(mx, my, CAMPAIGN_COUNT);
                if (hovNode >= 0) {
                    curHoverId = hovNode;
                } else {
                    int hovAct = hitTestCampaignAct(mx, my);
                    if (hovAct >= 0) curHoverId = 50 + hovAct;
                }
            }
        } else if (currentScreen == SCREEN_LEVEL_PLAY) {
            if (Renderer::isInside(mx, my, 860.f, 22.f, 180.f, 38.f)) curHoverId = 0;
            else if (Renderer::isInside(mx, my, 1060.f, 22.f, 185.f, 38.f)) curHoverId = 1;
            else if (Renderer::isInside(mx, my, 900.f, 668.f, 105.f, 42.f)) curHoverId = 2;
            else if (Renderer::isInside(mx, my, 1018.f, 668.f, 105.f, 42.f)) curHoverId = 3;
            else if (Renderer::isInside(mx, my, 1136.f, 668.f, 105.f, 42.f)) curHoverId = 4;
            else if (activeCampaignIdx >= 0 && campaign[activeCampaignIdx].levelId == 12 &&
                     Renderer::isInside(mx, my, 900.f, 718.f, 223.f, 36.f)) curHoverId = 5;
        } else if (currentScreen == SCREEN_RESULT) {
            if (Renderer::isInside(mx, my, static_cast<float>(WIN_W) * 0.5f - 235.f, 566.f, 215.f, 48.f)) curHoverId = 0;
            else if (Renderer::isInside(mx, my, static_cast<float>(WIN_W) * 0.5f + 20.f, 566.f, 215.f, 48.f)) curHoverId = 1;
        }

        if (currentScreen != lastHoverScreen) {
            lastHoverScreen = currentScreen;
            lastHoverId = curHoverId;
        } else if (curHoverId != lastHoverId) {
            if (curHoverId != -1) {
                if (currentScreen == SCREEN_CAMPAIGN_MAP || currentScreen == SCREEN_LEVEL_PLAY) {
                    playSfx(campaignClickSnd);
                } else {
                    playSfx(menuClickSnd);
                }
            }
            lastHoverId = curHoverId;
        }

        renderFrame(window, mx, my);
        window.display();
    }

    return 0;
}

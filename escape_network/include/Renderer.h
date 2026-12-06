#pragma once

#include "Graph.h"
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <optional>
#include <string>

namespace EscapeNetwork {

// Text alignment constants (no enum / enum class allowed)
static const int TEXT_ALIGN_LEFT   = 0;
static const int TEXT_ALIGN_CENTER = 1;
static const int TEXT_ALIGN_RIGHT  = 2;

struct TextCacheSlot {
    std::optional<sf::Text> text;
    std::string key;
    const sf::Font* fontPtr;
    unsigned int size;
    bool bold;
    int align;
    float lineSpacing;
    sf::Color lastColor;
    float lastX;
    float lastY;
    std::uint64_t lastFrame;
    bool used;

    TextCacheSlot()
        : fontPtr(nullptr), size(0), bold(false), align(TEXT_ALIGN_LEFT),
          lineSpacing(1.0f), lastColor(sf::Color::White),
          lastX(0.f), lastY(0.f), lastFrame(0), used(false) {}
};

// Fixed-capacity set-associative sf::Text pool (matches D1's VaultHeist::UiCache;
// no std::vector, no enum, no globals). Eliminates per-frame HarfBuzz text shaping.
struct TextCache {
    static const int TEXT_BUCKETS = 64;
    static const int TEXT_WAYS    = 4;
    static const int POOL_CAP     = TEXT_BUCKETS * TEXT_WAYS;

    TextCacheSlot slots[POOL_CAP];
    std::uint64_t frameTick;

    TextCache() : frameTick(0) {}
};

// Visual state constants (no enum / enum class allowed)
static const int VS_UNVISITED = 0; // Neutral grey
static const int VS_CURRENT   = 1; // Gold highlight + thick ring
static const int VS_FRONTIER  = 2; // Blue highlight
static const int VS_VISITED   = 3; // Muted teal/blue
static const int VS_ACCEPTED  = 4; // Green + [OK] / thick outline
static const int VS_REJECTED  = 5; // Red + [X] / warning outline

// D1 (Vault_Heist) shared palette helpers (functions, not global variables)
static inline sf::Color d1Green()       { return sf::Color(0, 255, 65); }
static inline sf::Color d1GreenDim()    { return sf::Color(74, 122, 74); }
static inline sf::Color d1GreenSubtle() { return sf::Color(120, 195, 120); }
static inline sf::Color d1Gold()        { return sf::Color(255, 210, 40); }
static inline sf::Color d1PanelFill()   { return sf::Color(6, 14, 10, 228); }
static inline sf::Color d1BtnFill()     { return sf::Color(5, 16, 9, 225); }
static inline sf::Color d1BtnHovFill()  { return sf::Color(10, 38, 18, 240); }
static inline sf::Color d1TextBody()    { return sf::Color(218, 238, 224); }
static inline sf::Color d1Red()         { return sf::Color(245, 85, 85); }

struct GraphVisuals {
    int* vertexStates;
    int* edgeStates;
    double* edgeFlow;
    std::string* vertexBadges;
    int vertexCount;
    int edgeCount;

    GraphVisuals()
        : vertexStates(nullptr), edgeStates(nullptr), edgeFlow(nullptr),
          vertexBadges(nullptr), vertexCount(0), edgeCount(0) {}

    ~GraphVisuals() {
        clear();
    }

    GraphVisuals(const GraphVisuals&) = delete;
    GraphVisuals& operator=(const GraphVisuals&) = delete;

    void clear() {
        delete[] vertexStates;
        delete[] edgeStates;
        delete[] edgeFlow;
        delete[] vertexBadges;
        vertexStates = nullptr;
        edgeStates = nullptr;
        edgeFlow = nullptr;
        vertexBadges = nullptr;
        vertexCount = 0;
        edgeCount = 0;
    }

    void resizeFor(const Graph& g) {
        clear();
        vertexCount = g.getVertexCount();
        edgeCount = g.getEdgeCount();
        if (vertexCount > 0) {
            vertexStates = new int[vertexCount];
            vertexBadges = new std::string[vertexCount];
            for (int i = 0; i < vertexCount; ++i) {
                vertexStates[i] = VS_UNVISITED;
                vertexBadges[i] = "";
            }
        }
        if (edgeCount > 0) {
            edgeStates = new int[edgeCount];
            edgeFlow = new double[edgeCount];
            for (int i = 0; i < edgeCount; ++i) {
                edgeStates[i] = VS_UNVISITED;
                edgeFlow[i] = 0.0;
            }
        }
    }
};

class Renderer {
public:
    Renderer() = default;

    // Draws the D1-style subtle green blueprint grid inside the graph canvas (cached VertexArray)
    void drawCanvasGrid(sf::RenderTarget& target,
                        float x, float y, float w, float h) const;

    // Draws the graph inside a canvas offset (canvasX, canvasY)
    void drawGraph(sf::RenderTarget& target,
                   const sf::Font& font,
                   const Graph& graph,
                   const GraphVisuals& visuals,
                   float canvasX,
                   float canvasY,
                   int hoveredVertexId = -1,
                   TextCache* cache = nullptr,
                   bool showNodeBadges = true) const;

    // Returns vertex id under mouse (mx, my), or -1 if none
    int hitTestVertex(const Graph& graph,
                      float mx,
                      float my,
                      float canvasX,
                      float canvasY,
                      float radius = 24.f) const;

    // Returns edge id under mouse (mx, my), or -1 if none
    int hitTestEdge(const Graph& graph,
                    float mx,
                    float my,
                    float canvasX,
                    float canvasY,
                    float tolerance = 12.f) const;

    // D1-matching corner accent brackets (exact 8-rect pattern from Vault_Heist run_render.inc)
    static void drawCornerAccents(sf::RenderTarget& target,
                                  float x, float y, float w, float h,
                                  sf::Color color = sf::Color(0, 255, 65),
                                  float len = 14.f, float thk = 3.f);

    // Reusable UI helpers (matching Vault_Heist dark/green panel chrome)
    static void drawPanel(sf::RenderTarget& target,
                          float x, float y, float w, float h,
                          sf::Color fill = sf::Color(6, 14, 10, 228),
                          sf::Color outline = sf::Color(0, 255, 65),
                          float thickness = 1.5f,
                          bool cornerAccents = true,
                          float accentLen = 14.f,
                          float accentThk = 3.f);

    // Pooled text renderer (caches sf::Text geometry across frames when cache != nullptr)
    static void drawText(sf::RenderTarget& target,
                         TextCache* cache,
                         const sf::Font& font,
                         const std::string& str,
                         unsigned int charSize,
                         sf::Color color,
                         float x, float y,
                         bool bold = false,
                         int align = TEXT_ALIGN_LEFT,
                         float lineSpacing = 1.0f);

    static void drawButton(sf::RenderTarget& target,
                           const sf::Font& font,
                           const std::string& label,
                           float x, float y, float w, float h,
                           bool hovered,
                           sf::Color fill = sf::Color(5, 16, 9, 225),
                           sf::Color outline = sf::Color(0, 255, 65),
                           unsigned int charSize = 15,
                           bool cornerAccents = true,
                           TextCache* cache = nullptr);

    // D1-matching outer green border, top-right SECURE SYSTEM badge, and bottom status bar
    static void drawScreenChrome(sf::RenderTarget& target,
                                 const sf::Font& menuFont,
                                 float w, float h,
                                 const std::string& footerLeft = "ESCAPE NETWORK  |  v1.0.0",
                                 const std::string& footerRight = "",
                                 bool showTopRightBadge = true,
                                 TextCache* cache = nullptr);

    // D1-matching split-color title ("GREEN " + "WHITE")
    static void drawSplitTitle(sf::RenderTarget& target,
                               const sf::Font& menuFont,
                               const std::string& greenPart,
                               const std::string& whitePart,
                               unsigned int charSize,
                               float x, float y,
                               bool centered = false,
                               TextCache* cache = nullptr);

    static float measureTextWidth(const sf::Font& font,
                                  const std::string& str,
                                  unsigned int charSize,
                                  bool bold = false);

    static bool isInside(float mx, float my, float x, float y, float w, float h);

private:
    mutable sf::VertexArray m_gridVertices;
    mutable bool m_gridBuilt = false;
    mutable float m_gridX = 0.f;
    mutable float m_gridY = 0.f;
    mutable float m_gridW = 0.f;
    mutable float m_gridH = 0.f;

    static sf::Color vertexFillColor(int state);
    static sf::Color vertexOutlineColor(int state);
    static sf::Color edgeColor(int state);
    static std::string stateTag(int state);
};

} // namespace EscapeNetwork

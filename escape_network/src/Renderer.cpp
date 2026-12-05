#include "Renderer.h"
#include <cmath>
#include <iomanip>
#include <sstream>

namespace EscapeNetwork {

namespace {
std::string formatNum(double val) {
    std::ostringstream oss;
    if (std::abs(val - std::round(val)) < 1e-6) {
        oss << static_cast<long long>(std::round(val));
    } else {
        oss << std::fixed << std::setprecision(1) << val;
    }
    return oss.str();
}

static inline std::uint8_t clampByte(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return static_cast<std::uint8_t>(v);
}
} // namespace

sf::Color Renderer::vertexFillColor(int state) {
    switch (state) {
        case VS_CURRENT:  return sf::Color(115, 86, 20);
        case VS_FRONTIER: return sf::Color(28, 66, 120);
        case VS_VISITED:  return sf::Color(22, 84, 92);
        case VS_ACCEPTED: return sf::Color(14, 78, 36);
        case VS_REJECTED: return sf::Color(110, 32, 36);
        case VS_UNVISITED:
        default:          return sf::Color(32, 42, 46);
    }
}

sf::Color Renderer::vertexOutlineColor(int state) {
    switch (state) {
        case VS_CURRENT:  return sf::Color(255, 210, 40);
        case VS_FRONTIER: return sf::Color(80, 175, 250);
        case VS_VISITED:  return sf::Color(70, 195, 200);
        case VS_ACCEPTED: return sf::Color(0, 255, 65);
        case VS_REJECTED: return sf::Color(245, 85, 85);
        case VS_UNVISITED:
        default:          return sf::Color(135, 155, 150);
    }
}

sf::Color Renderer::edgeColor(int state) {
    switch (state) {
        case VS_CURRENT:  return sf::Color(255, 210, 40);
        case VS_FRONTIER: return sf::Color(80, 175, 250);
        case VS_VISITED:  return sf::Color(70, 180, 190);
        case VS_ACCEPTED: return sf::Color(0, 255, 65);
        case VS_REJECTED: return sf::Color(245, 85, 85);
        case VS_UNVISITED:
        default:          return sf::Color(100, 125, 118);
    }
}

std::string Renderer::stateTag(int state) {
    switch (state) {
        case VS_CURRENT:  return "*";
        case VS_FRONTIER: return "?";
        case VS_VISITED:  return "~";
        case VS_ACCEPTED: return "OK";
        case VS_REJECTED: return "X";
        case VS_UNVISITED:
        default:          return "";
    }
}

void Renderer::drawCanvasGrid(sf::RenderTarget& target,
                              float x, float y, float w, float h) const {
    if (w <= 0.f || h <= 0.f) return;

    if (!m_gridBuilt ||
        std::fabs(m_gridX - x) > 0.5f ||
        std::fabs(m_gridY - y) > 0.5f ||
        std::fabs(m_gridW - w) > 0.5f ||
        std::fabs(m_gridH - h) > 0.5f) {
        m_gridVertices.clear();
        m_gridVertices.setPrimitiveType(sf::PrimitiveType::Lines);

        // Matches D1's dense green blueprint grid (~35 cols across canvas, major every 5th line)
        const float step = 24.f;
        const sf::Color minorCol(12, 46, 23, 175);
        const sf::Color majorCol(24, 92, 46, 225);

        const float right  = x + w;
        const float bottom = y + h;

        int colIdx = 1;
        for (float gx = x + step; gx < right - 0.5f; gx += step, ++colIdx) {
            const sf::Color c = ((colIdx % 5) == 0) ? majorCol : minorCol;
            m_gridVertices.append(sf::Vertex({gx, y}, c));
            m_gridVertices.append(sf::Vertex({gx, bottom}, c));
        }

        int rowIdx = 1;
        for (float gy = y + step; gy < bottom - 0.5f; gy += step, ++rowIdx) {
            const sf::Color c = ((rowIdx % 5) == 0) ? majorCol : minorCol;
            m_gridVertices.append(sf::Vertex({x, gy}, c));
            m_gridVertices.append(sf::Vertex({right, gy}, c));
        }

        m_gridX = x;
        m_gridY = y;
        m_gridW = w;
        m_gridH = h;
        m_gridBuilt = true;
    }

    if (m_gridVertices.getVertexCount() > 0) {
        target.draw(m_gridVertices);
    }
}

void Renderer::drawGraph(sf::RenderTarget& target,
                         const sf::Font& font,
                         const Graph& graph,
                         const GraphVisuals& visuals,
                         float canvasX,
                         float canvasY,
                         int hoveredVertexId,
                         TextCache* cache,
                         bool showNodeBadges) const {
    const int vCount = graph.getVertexCount();
    const int eCount = graph.getEdgeCount();
    const float nodeRadius = 24.f;

    // 1. Draw Edges (lines + arrows first, then collision-resolved label pills)
    static const int MAX_DRAW_EDGES = 128;
    struct EdgeLabelItem {
        float lx;
        float ly;
        float ux;
        float uy;
        float nx;
        float ny;
        float pw;
        float ph;
        sf::Color col;
        std::string text;
        bool valid;
        EdgeLabelItem()
            : lx(0.f), ly(0.f), ux(1.f), uy(0.f), nx(0.f), ny(1.f),
              pw(0.f), ph(18.f), col(sf::Color::White), valid(false) {}
    };
    EdgeLabelItem edgeLabels[MAX_DRAW_EDGES];
    int labelCount = 0;

    for (int i = 0; i < eCount; ++i) {
        const Edge* ePtr = graph.getEdge(i);
        if (!ePtr) continue;
        const Edge& e = *ePtr;
        const Vertex* u = graph.getVertex(e.from);
        const Vertex* v = graph.getVertex(e.to);
        if (!u || !v) continue;

        int st = (visuals.edgeStates && i < visuals.edgeCount) ? visuals.edgeStates[i] : VS_UNVISITED;
        sf::Color col = edgeColor(st);

        float x1 = canvasX + u->x;
        float y1 = canvasY + u->y;
        float x2 = canvasX + v->x;
        float y2 = canvasY + v->y;

        float dx = x2 - x1;
        float dy = y2 - y1;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len < 1e-3f) continue;

        float ux = dx / len;
        float uy = dy / len;

        float thick = (st == VS_ACCEPTED || st == VS_CURRENT) ? 4.f : 2.2f;
        sf::RectangleShape lineRect({len, thick});
        lineRect.setOrigin({0.f, thick * 0.5f});
        lineRect.setPosition({x1, y1});
        lineRect.setRotation(sf::radians(std::atan2(dy, dx)));
        lineRect.setFillColor(col);
        target.draw(lineRect);

        // Directed arrowhead at target perimeter
        if (e.directed) {
            float tipX = x2 - ux * (nodeRadius + 2.f);
            float tipY = y2 - uy * (nodeRadius + 2.f);
            float backX = tipX - ux * 12.f;
            float backY = tipY - uy * 12.f;
            float px = -uy * 6.f;
            float py = ux * 6.f;

            sf::ConvexShape arrow(3);
            arrow.setPoint(0, {tipX, tipY});
            arrow.setPoint(1, {backX + px, backY + py});
            arrow.setPoint(2, {backX - px, backY - py});
            arrow.setFillColor(col);
            target.draw(arrow);
        }

        // Queue edge label for collision-aware placement
        std::string lbl;
        if (e.capacity > 0.0) {
            double fl = (visuals.edgeFlow && i < visuals.edgeCount) ? visuals.edgeFlow[i] : 0.0;
            lbl = formatNum(fl) + "/" + formatNum(e.capacity);
        } else {
            lbl = formatNum(e.weight);
        }
        std::string tag = stateTag(st);
        if (!tag.empty()) lbl += " [" + tag + "]";

        const float nx = -uy;
        const float ny = ux;
        const float midX = (x1 + x2) * 0.5f + nx * 14.f;
        const float midY = (y1 + y2) * 0.5f + ny * 14.f;
        const float pw = static_cast<float>(lbl.size()) * 7.5f + 10.f;

        if (labelCount < MAX_DRAW_EDGES) {
            EdgeLabelItem& item = edgeLabels[labelCount++];
            item.lx = midX;
            item.ly = midY;
            item.ux = ux;
            item.uy = uy;
            item.nx = nx;
            item.ny = ny;
            item.pw = pw;
            item.ph = 18.f;
            item.col = col;
            item.text = lbl;
            item.valid = true;
        }
    }

    // Resolve any overlapping/too-close edge labels by nudging perpendicular to
    // each edge's direction (general across all crossing/parallel edge layouts).
    const float labelPad = 10.f;
    const float perpNudge = 12.f;
    for (int iter = 0; iter < 6; ++iter) {
        bool anyOverlap = false;
        for (int i = 0; i < labelCount; ++i) {
            if (!edgeLabels[i].valid) continue;
            for (int j = i + 1; j < labelCount; ++j) {
                if (!edgeLabels[j].valid) continue;
                const float reqX = (edgeLabels[i].pw + edgeLabels[j].pw) * 0.5f + labelPad;
                const float reqY = (edgeLabels[i].ph + edgeLabels[j].ph) * 0.5f + labelPad;
                const float diffX = edgeLabels[i].lx - edgeLabels[j].lx;
                const float diffY = edgeLabels[i].ly - edgeLabels[j].ly;
                if (std::fabs(diffX) < reqX && std::fabs(diffY) < reqY) {
                    anyOverlap = true;
                    const float nDot = edgeLabels[i].nx * edgeLabels[j].nx +
                                       edgeLabels[i].ny * edgeLabels[j].ny;
                    if (nDot < 0.5f) {
                        // Crossing edges: normals already diverge — push each further along its own normal
                        edgeLabels[i].lx += edgeLabels[i].nx * perpNudge;
                        edgeLabels[i].ly += edgeLabels[i].ny * perpNudge;
                        edgeLabels[j].lx += edgeLabels[j].nx * perpNudge;
                        edgeLabels[j].ly += edgeLabels[j].ny * perpNudge;
                    } else {
                        // Parallel / near-collinear edges: push onto opposite sides
                        edgeLabels[i].lx += edgeLabels[i].nx * perpNudge;
                        edgeLabels[i].ly += edgeLabels[i].ny * perpNudge;
                        edgeLabels[j].lx -= edgeLabels[j].nx * perpNudge;
                        edgeLabels[j].ly -= edgeLabels[j].ny * perpNudge;
                    }
                }
            }
        }
        if (!anyOverlap) break;
    }

    // Draw all edge label pills on top of all edge lines
    for (int i = 0; i < labelCount; ++i) {
        if (!edgeLabels[i].valid) continue;
        const EdgeLabelItem& item = edgeLabels[i];
        sf::RectangleShape pill({item.pw, item.ph});
        pill.setOrigin({item.pw * 0.5f, item.ph * 0.5f});
        pill.setPosition({item.lx, item.ly});
        pill.setFillColor(sf::Color(6, 14, 10, 235));
        pill.setOutlineThickness(1.f);
        pill.setOutlineColor(item.col);
        target.draw(pill);

        drawText(target, cache, font, item.text, 11, sf::Color(235, 248, 240),
                 item.lx, item.ly, false, TEXT_ALIGN_CENTER);
    }

    // 2. Draw Vertices
    for (int i = 0; i < vCount; ++i) {
        const Vertex* vPtr = graph.getVertex(i);
        if (!vPtr) continue;
        const Vertex& v = *vPtr;
        int st = (visuals.vertexStates && i < visuals.vertexCount) ? visuals.vertexStates[i] : VS_UNVISITED;
        bool hovered = (v.id == hoveredVertexId);

        float vx = canvasX + v.x;
        float vy = canvasY + v.y;

        if (hovered || st == VS_CURRENT || st == VS_ACCEPTED) {
            sf::CircleShape halo(nodeRadius + 5.f, 24);
            halo.setOrigin({nodeRadius + 5.f, nodeRadius + 5.f});
            halo.setPosition({vx, vy});
            halo.setFillColor(sf::Color::Transparent);
            halo.setOutlineThickness(2.f);
            halo.setOutlineColor(hovered ? sf::Color(255, 255, 255, 180) : vertexOutlineColor(st));
            target.draw(halo);
        }

        sf::CircleShape circle(nodeRadius, 24);
        circle.setOrigin({nodeRadius, nodeRadius});
        circle.setPosition({vx, vy});
        circle.setFillColor(vertexFillColor(st));
        circle.setOutlineThickness((st == VS_UNVISITED) ? 2.f : 3.2f);
        circle.setOutlineColor(vertexOutlineColor(st));
        target.draw(circle);

        // Vertex ID inside circle
        drawText(target, cache, font, std::to_string(v.id), 15, sf::Color::White, vx, vy, false, TEXT_ALIGN_CENTER);

        // Vertex label consistently ABOVE circle (with dark backdrop pill to prevent edge overlap)
        const float lblW = measureTextWidth(font, v.label, 12, false);
        const float lblH = 14.f;
        const float lblBottomY = vy - nodeRadius - 11.f;
        const float lblCenterY = lblBottomY - lblH * 0.5f;

        sf::RectangleShape lblBg({lblW + 10.f, lblH + 4.f});
        lblBg.setOrigin({lblBg.getSize().x * 0.5f, lblBg.getSize().y * 0.5f});
        lblBg.setPosition({vx, lblCenterY});
        lblBg.setFillColor(sf::Color(6, 14, 10, 220));
        lblBg.setOutlineThickness(1.f);
        lblBg.setOutlineColor(sf::Color(0, 255, 65, 65));
        target.draw(lblBg);

        drawText(target, cache, font, v.label, 12, sf::Color(224, 244, 232), vx, lblCenterY, false, TEXT_ALIGN_CENTER);

        // Per-mission node info badge below circle (toggled via Settings -> Node Badges)
        if (showNodeBadges && visuals.vertexBadges && i < visuals.vertexCount && !visuals.vertexBadges[i].empty()) {
            const std::string& bStr = visuals.vertexBadges[i];
            const float bw = measureTextWidth(font, bStr, 10, false);
            const float badgeY = vy + nodeRadius + 13.f;
            sf::RectangleShape bPill({bw + 10.f, 16.f});
            bPill.setOrigin({bPill.getSize().x * 0.5f, bPill.getSize().y * 0.5f});
            bPill.setPosition({vx, badgeY});
            bPill.setFillColor(sf::Color(10, 22, 16, 230));
            bPill.setOutlineThickness(1.f);
            bPill.setOutlineColor(sf::Color(255, 210, 40, 175));
            target.draw(bPill);

            drawText(target, cache, font, bStr, 10, d1Gold(), vx, badgeY, false, TEXT_ALIGN_CENTER);
        }

        // Non-colour secondary symbol badge on top-right
        std::string tag = stateTag(st);
        if (!tag.empty()) {
            sf::CircleShape badge(9.f, 16);
            badge.setOrigin({9.f, 9.f});
            badge.setPosition({vx + nodeRadius - 2.f, vy - nodeRadius + 2.f});
            badge.setFillColor(vertexOutlineColor(st));
            target.draw(badge);

            drawText(target, cache, font, tag, 9, sf::Color(6, 14, 10),
                     vx + nodeRadius - 2.f, vy - nodeRadius + 2.f, false, TEXT_ALIGN_CENTER);
        }
    }
}

int Renderer::hitTestVertex(const Graph& graph,
                            float mx,
                            float my,
                            float canvasX,
                            float canvasY,
                            float radius) const {
    const int vCount = graph.getVertexCount();
    for (int i = 0; i < vCount; ++i) {
        const Vertex* vPtr = graph.getVertex(i);
        if (!vPtr) continue;
        float dx = mx - (canvasX + vPtr->x);
        float dy = my - (canvasY + vPtr->y);
        if (dx * dx + dy * dy <= radius * radius) {
            return vPtr->id;
        }
    }
    return -1;
}

int Renderer::hitTestEdge(const Graph& graph,
                          float mx,
                          float my,
                          float canvasX,
                          float canvasY,
                          float tolerance) const {
    const int eCount = graph.getEdgeCount();
    int bestEdge = -1;
    float bestDistSq = tolerance * tolerance;

    for (int i = 0; i < eCount; ++i) {
        const Edge* ePtr = graph.getEdge(i);
        if (!ePtr) continue;
        const Vertex* u = graph.getVertex(ePtr->from);
        const Vertex* v = graph.getVertex(ePtr->to);
        if (!u || !v) continue;

        float x1 = canvasX + u->x;
        float y1 = canvasY + u->y;
        float x2 = canvasX + v->x;
        float y2 = canvasY + v->y;

        float dx = x2 - x1;
        float dy = y2 - y1;
        float lenSq = dx * dx + dy * dy;
        if (lenSq < 1e-4f) continue;

        float t = ((mx - x1) * dx + (my - y1) * dy) / lenSq;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float px = x1 + t * dx;
        float py = y1 + t * dy;
        float distSq = (mx - px) * (mx - px) + (my - py) * (my - py);
        if (distSq <= bestDistSq) {
            bestDistSq = distSq;
            bestEdge = ePtr->id;
        }

        // Also allow clicking the offset weight/capacity pill
        float len = std::sqrt(lenSq);
        float ux = dx / len;
        float uy = dy / len;
        float midX = (x1 + x2) * 0.5f - uy * 14.f;
        float midY = (y1 + y2) * 0.5f + ux * 14.f;
        if (mx >= midX - 24.f && mx <= midX + 24.f && my >= midY - 11.f && my <= midY + 11.f) {
            return ePtr->id;
        }
    }
    return bestEdge;
}

void Renderer::drawCornerAccents(sf::RenderTarget& target,
                                 float x, float y, float w, float h,
                                 sf::Color color, float len, float thk) {
    sf::RectangleShape c1({len, thk}); c1.setPosition({x - 1.f, y - 1.f}); c1.setFillColor(color); target.draw(c1);
    sf::RectangleShape c2({thk, len}); c2.setPosition({x - 1.f, y - 1.f}); c2.setFillColor(color); target.draw(c2);
    sf::RectangleShape c3({len, thk}); c3.setPosition({x + w - len + 1.f, y - 1.f}); c3.setFillColor(color); target.draw(c3);
    sf::RectangleShape c4({thk, len}); c4.setPosition({x + w - thk + 1.f, y - 1.f}); c4.setFillColor(color); target.draw(c4);
    sf::RectangleShape c5({len, thk}); c5.setPosition({x - 1.f, y + h - thk + 1.f}); c5.setFillColor(color); target.draw(c5);
    sf::RectangleShape c6({thk, len}); c6.setPosition({x - 1.f, y + h - len + 1.f}); c6.setFillColor(color); target.draw(c6);
    sf::RectangleShape c7({len, thk}); c7.setPosition({x + w - len + 1.f, y + h - thk + 1.f}); c7.setFillColor(color); target.draw(c7);
    sf::RectangleShape c8({thk, len}); c8.setPosition({x + w - thk + 1.f, y + h - len + 1.f}); c8.setFillColor(color); target.draw(c8);
}

void Renderer::drawPanel(sf::RenderTarget& target,
                         float x, float y, float w, float h,
                         sf::Color fill, sf::Color outline, float thickness,
                         bool cornerAccents, float accentLen, float accentThk) {
    sf::RectangleShape rect({w, h});
    rect.setPosition({x, y});
    rect.setFillColor(fill);
    rect.setOutlineThickness(thickness);
    rect.setOutlineColor(outline);
    target.draw(rect);

    if (cornerAccents) {
        drawCornerAccents(target, x, y, w, h, outline, accentLen, accentThk);
    }
}

void Renderer::drawText(sf::RenderTarget& target,
                        TextCache* cache,
                        const sf::Font& font,
                        const std::string& str,
                        unsigned int charSize,
                        sf::Color color,
                        float x, float y,
                        bool bold,
                        int align,
                        float lineSpacing) {
    auto applyOrigin = [](sf::Text& tx, int al) {
        if (al == TEXT_ALIGN_CENTER) {
            auto b = tx.getLocalBounds();
            tx.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y * 0.5f});
        } else if (al == TEXT_ALIGN_RIGHT) {
            auto b = tx.getLocalBounds();
            tx.setOrigin({b.position.x + b.size.x, 0.f});
        } else {
            tx.setOrigin({0.f, 0.f});
        }
    };

    if (!cache) {
        sf::Text tx(font, str, charSize);
        if (bold) tx.setStyle(sf::Text::Bold);
        if (lineSpacing != 1.0f) tx.setLineSpacing(lineSpacing);
        applyOrigin(tx, align);
        tx.setFillColor(color);
        tx.setPosition({x, y});
        target.draw(tx);
        return;
    }

    const sf::Font* fPtr = &font;
    std::uint64_t h = 14695981039346656037ULL;
    for (std::size_t i = 0; i < str.size(); ++i) {
        h ^= static_cast<unsigned char>(str[i]);
        h *= 1099511628211ULL;
    }
    h ^= reinterpret_cast<std::uintptr_t>(fPtr) * 11400714819323198485ULL;
    h ^= static_cast<std::uint64_t>(charSize) * 2654435761ULL;
    h ^= (bold ? 0x9e3779b97f4a7c15ULL : 0ULL);
    h ^= static_cast<std::uint64_t>(align) * 0x517cc1b727220a95ULL;
    h ^= (h >> 33);

    const int bucket = static_cast<int>(h & static_cast<std::uint64_t>(TextCache::TEXT_BUCKETS - 1));
    const int base = bucket * TextCache::TEXT_WAYS;

    int targetSlot = -1;
    std::uint64_t oldestTick = ~0ULL;
    int oldestSlot = base;

    for (int w = 0; w < TextCache::TEXT_WAYS; ++w) {
        TextCacheSlot& slot = cache->slots[base + w];
        if (slot.used) {
            if (slot.fontPtr == fPtr &&
                slot.size == charSize &&
                slot.bold == bold &&
                slot.align == align &&
                std::abs(slot.lineSpacing - lineSpacing) < 1e-4f &&
                slot.key == str) {
                sf::Text& tx = *slot.text;
                slot.lastFrame = cache->frameTick;
                if (slot.lastColor != color) {
                    tx.setFillColor(color);
                    slot.lastColor = color;
                }
                if (slot.lastX != x || slot.lastY != y) {
                    tx.setPosition({x, y});
                    slot.lastX = x;
                    slot.lastY = y;
                }
                target.draw(tx);
                return;
            }
            if (slot.lastFrame < oldestTick) {
                oldestTick = slot.lastFrame;
                oldestSlot = base + w;
            }
        } else if (targetSlot < 0) {
            targetSlot = base + w;
        }
    }

    if (targetSlot < 0) targetSlot = oldestSlot;
    cache->frameTick++;

    TextCacheSlot& slot = cache->slots[targetSlot];
    slot.key = str;
    slot.fontPtr = fPtr;
    slot.size = charSize;
    slot.bold = bold;
    slot.align = align;
    slot.lineSpacing = lineSpacing;
    slot.used = true;
    slot.lastFrame = cache->frameTick;

    if (!slot.text.has_value()) {
        slot.text.emplace(font, slot.key, charSize);
    } else {
        slot.text->setFont(font);
        slot.text->setString(slot.key);
        slot.text->setCharacterSize(charSize);
    }
    slot.text->setStyle(bold ? sf::Text::Bold : sf::Text::Regular);
    slot.text->setLineSpacing(lineSpacing);
    applyOrigin(*slot.text, align);
    slot.text->setFillColor(color);
    slot.text->setPosition({x, y});
    slot.lastColor = color;
    slot.lastX = x;
    slot.lastY = y;
    target.draw(*slot.text);
}

void Renderer::drawButton(sf::RenderTarget& target,
                          const sf::Font& font,
                          const std::string& label,
                          float x, float y, float w, float h,
                          bool hovered,
                          sf::Color fill,
                          sf::Color outline,
                          unsigned int charSize,
                          bool cornerAccents,
                          TextCache* cache) {
    sf::Color drawFill = fill;
    if (hovered) {
        drawFill = sf::Color(
            clampByte(static_cast<int>(fill.r) + 12),
            clampByte(static_cast<int>(fill.g) + 26),
            clampByte(static_cast<int>(fill.b) + 12),
            clampByte(static_cast<int>(fill.a) + 15)
        );
    }

    sf::Color drawOutline = hovered
        ? outline
        : sf::Color(outline.r, outline.g, outline.b, 175);

    sf::RectangleShape rect({w, h});
    rect.setPosition({x, y});
    rect.setFillColor(drawFill);
    rect.setOutlineThickness(hovered ? 2.f : 1.5f);
    rect.setOutlineColor(drawOutline);
    target.draw(rect);

    if (cornerAccents) {
        float cLen = (h < 44.f) ? 7.f : 10.f;
        float cThk = (h < 44.f) ? 2.f : 2.5f;
        drawCornerAccents(target, x, y, w, h, hovered ? outline : drawOutline, cLen, cThk);
    }

    drawText(target, cache, font, label, charSize,
             hovered ? outline : sf::Color(228, 245, 232),
             x + w * 0.5f, y + h * 0.5f, hovered, TEXT_ALIGN_CENTER);
}

float Renderer::measureTextWidth(const sf::Font& font,
                                 const std::string& str,
                                 unsigned int charSize,
                                 bool bold) {
    float curW = 0.f;
    float maxW = 0.f;
    char32_t prev = 0;
    for (std::size_t i = 0; i < str.size(); ++i) {
        char32_t ch = static_cast<char32_t>(static_cast<unsigned char>(str[i]));
        if (ch == U'\r') continue;
        if (ch == U'\n') {
            if (curW > maxW) maxW = curW;
            curW = 0.f;
            prev = 0;
            continue;
        }
        if (prev != 0) curW += font.getKerning(prev, ch, charSize, bold);
        curW += font.getGlyph(ch, charSize, bold).advance;
        prev = ch;
    }
    return (curW > maxW) ? curW : maxW;
}

void Renderer::drawSplitTitle(sf::RenderTarget& target,
                              const sf::Font& menuFont,
                              const std::string& greenPart,
                              const std::string& whitePart,
                              unsigned int charSize,
                              float x, float y,
                              bool centered,
                              TextCache* cache) {
    float w1 = measureTextWidth(menuFont, greenPart, charSize, true);
    float w2 = centered ? measureTextWidth(menuFont, whitePart, charSize, true) : 0.f;
    float startX = centered ? (x - (w1 + w2) * 0.5f) : x;

    drawText(target, cache, menuFont, greenPart, charSize, d1Green(), startX, y, true, TEXT_ALIGN_LEFT);
    drawText(target, cache, menuFont, whitePart, charSize, sf::Color::White, startX + w1, y, true, TEXT_ALIGN_LEFT);
}

void Renderer::drawScreenChrome(sf::RenderTarget& target,
                                const sf::Font& menuFont,
                                float w, float h,
                                const std::string& footerLeft,
                                const std::string& footerRight,
                                bool showTopRightBadge,
                                TextCache* cache) {
    const sf::Color bright = d1Green();

    // Outer thin green frame
    sf::RectangleShape screenBorder({w - 32.f, h - 32.f});
    screenBorder.setPosition({16.f, 16.f});
    screenBorder.setFillColor(sf::Color::Transparent);
    screenBorder.setOutlineColor(sf::Color(bright.r, bright.g, bright.b, 110));
    screenBorder.setOutlineThickness(1.f);
    target.draw(screenBorder);

    // Top-right "SECURE SYSTEM" indicator
    if (showTopRightBadge) {
        drawText(target, cache, menuFont, "SECURE SYSTEM", 13, sf::Color::White,
                 w - 58.f, 30.f, false, TEXT_ALIGN_RIGHT);

        sf::RectangleShape topSq({9.f, 9.f});
        topSq.setPosition({w - 43.f, 33.f});
        topSq.setFillColor(bright);
        target.draw(topSq);
    }

    // Bottom horizontal green line
    sf::RectangleShape bottomLine({w - 32.f, 1.f});
    bottomLine.setPosition({16.f, h - 54.f});
    bottomLine.setFillColor(bright);
    target.draw(bottomLine);

    // Bottom-left and bottom-right green squares
    sf::RectangleShape blSq({9.f, 9.f});
    blSq.setPosition({30.f, h - 37.f});
    blSq.setFillColor(bright);
    target.draw(blSq);

    sf::RectangleShape brSq({9.f, 9.f});
    brSq.setPosition({w - 39.f, h - 37.f});
    brSq.setFillColor(bright);
    target.draw(brSq);

    if (!footerLeft.empty()) {
        drawText(target, cache, menuFont, footerLeft, 13, sf::Color::White,
                 52.f, h - 41.f, false, TEXT_ALIGN_LEFT);
    }

    if (!footerRight.empty()) {
        drawText(target, cache, menuFont, footerRight, 13, d1GreenSubtle(),
                 w - 52.f, h - 41.f, false, TEXT_ALIGN_RIGHT);
    }
}

bool Renderer::isInside(float mx, float my, float x, float y, float w, float h) {
    return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

} // namespace EscapeNetwork

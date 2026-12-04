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

void Renderer::drawGraph(sf::RenderTarget& target,
                         const sf::Font& font,
                         const Graph& graph,
                         const GraphVisuals& visuals,
                         float canvasX,
                         float canvasY,
                         int hoveredVertexId) const {
    const int vCount = graph.getVertexCount();
    const int eCount = graph.getEdgeCount();
    const float nodeRadius = 24.f;

    // 1. Draw Edges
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

        // Edge label (capacity if > 0, else weight; include state tag as secondary cue)
        std::string lbl;
        if (e.capacity > 0.0) {
            double fl = (visuals.edgeFlow && i < visuals.edgeCount) ? visuals.edgeFlow[i] : 0.0;
            lbl = formatNum(fl) + "/" + formatNum(e.capacity);
        } else {
            lbl = formatNum(e.weight);
        }
        std::string tag = stateTag(st);
        if (!tag.empty()) lbl += " [" + tag + "]";

        float midX = (x1 + x2) * 0.5f - uy * 14.f;
        float midY = (y1 + y2) * 0.5f + ux * 14.f;

        sf::RectangleShape pill({static_cast<float>(lbl.size()) * 7.5f + 10.f, 18.f});
        pill.setOrigin({pill.getSize().x * 0.5f, pill.getSize().y * 0.5f});
        pill.setPosition({midX, midY});
        pill.setFillColor(sf::Color(6, 14, 10, 235));
        pill.setOutlineThickness(1.f);
        pill.setOutlineColor(col);
        target.draw(pill);

        sf::Text wtText(font, lbl, 11);
        wtText.setFillColor(sf::Color(235, 248, 240));
        auto wb = wtText.getLocalBounds();
        wtText.setOrigin({wb.position.x + wb.size.x * 0.5f, wb.position.y + wb.size.y * 0.5f});
        wtText.setPosition({midX, midY});
        target.draw(wtText);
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
            sf::CircleShape halo(nodeRadius + 5.f);
            halo.setOrigin({nodeRadius + 5.f, nodeRadius + 5.f});
            halo.setPosition({vx, vy});
            halo.setFillColor(sf::Color::Transparent);
            halo.setOutlineThickness(2.f);
            halo.setOutlineColor(hovered ? sf::Color(255, 255, 255, 180) : vertexOutlineColor(st));
            target.draw(halo);
        }

        sf::CircleShape circle(nodeRadius);
        circle.setOrigin({nodeRadius, nodeRadius});
        circle.setPosition({vx, vy});
        circle.setFillColor(vertexFillColor(st));
        circle.setOutlineThickness((st == VS_UNVISITED) ? 2.f : 3.2f);
        circle.setOutlineColor(vertexOutlineColor(st));
        target.draw(circle);

        // Vertex ID inside circle
        sf::Text idTxt(font, std::to_string(v.id), 15);
        idTxt.setFillColor(sf::Color::White);
        auto ib = idTxt.getLocalBounds();
        idTxt.setOrigin({ib.position.x + ib.size.x * 0.5f, ib.position.y + ib.size.y * 0.5f});
        idTxt.setPosition({vx, vy});
        target.draw(idTxt);

        // Vertex label consistently ABOVE circle (with dark backdrop pill to prevent edge overlap)
        sf::Text lblTxt(font, v.label, 12);
        lblTxt.setFillColor(sf::Color(224, 244, 232));
        auto lb = lblTxt.getLocalBounds();
        const float lblBottomY = vy - nodeRadius - 11.f;
        const float lblCenterY = lblBottomY - lb.size.y * 0.5f;

        sf::RectangleShape lblBg({lb.size.x + 10.f, lb.size.y + 6.f});
        lblBg.setOrigin({lblBg.getSize().x * 0.5f, lblBg.getSize().y * 0.5f});
        lblBg.setPosition({vx, lblCenterY});
        lblBg.setFillColor(sf::Color(6, 14, 10, 220));
        lblBg.setOutlineThickness(1.f);
        lblBg.setOutlineColor(sf::Color(0, 255, 65, 65));
        target.draw(lblBg);

        lblTxt.setOrigin({lb.position.x + lb.size.x * 0.5f, lb.position.y + lb.size.y * 0.5f});
        lblTxt.setPosition({vx, lblCenterY});
        target.draw(lblTxt);

        // Non-colour secondary symbol badge on top-right
        std::string tag = stateTag(st);
        if (!tag.empty()) {
            sf::CircleShape badge(9.f);
            badge.setOrigin({9.f, 9.f});
            badge.setPosition({vx + nodeRadius - 2.f, vy - nodeRadius + 2.f});
            badge.setFillColor(vertexOutlineColor(st));
            target.draw(badge);

            sf::Text tagTxt(font, tag, 9);
            tagTxt.setFillColor(sf::Color(6, 14, 10));
            auto tb = tagTxt.getLocalBounds();
            tagTxt.setOrigin({tb.position.x + tb.size.x * 0.5f, tb.position.y + tb.size.y * 0.5f});
            tagTxt.setPosition({vx + nodeRadius - 2.f, vy - nodeRadius + 2.f});
            target.draw(tagTxt);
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

void Renderer::drawButton(sf::RenderTarget& target,
                          const sf::Font& font,
                          const std::string& label,
                          float x, float y, float w, float h,
                          bool hovered,
                          sf::Color fill,
                          sf::Color outline,
                          unsigned int charSize,
                          bool cornerAccents) {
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

    sf::Text txt(font, label, charSize);
    if (hovered) txt.setStyle(sf::Text::Bold);
    txt.setFillColor(hovered ? outline : sf::Color(228, 245, 232));
    auto b = txt.getLocalBounds();
    txt.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y * 0.5f});
    txt.setPosition({x + w * 0.5f, y + h * 0.5f});
    target.draw(txt);
}

float Renderer::measureTextWidth(const sf::Font& font,
                                 const std::string& str,
                                 unsigned int charSize,
                                 bool bold) {
    sf::Text t(font, str, charSize);
    if (bold) t.setStyle(sf::Text::Bold);
    auto b = t.getLocalBounds();
    return b.position.x + b.size.x;
}

void Renderer::drawSplitTitle(sf::RenderTarget& target,
                              const sf::Font& menuFont,
                              const std::string& greenPart,
                              const std::string& whitePart,
                              unsigned int charSize,
                              float x, float y,
                              bool centered) {
    float w1 = measureTextWidth(menuFont, greenPart, charSize, true);
    float w2 = measureTextWidth(menuFont, whitePart, charSize, true);
    float startX = centered ? (x - (w1 + w2) * 0.5f) : x;

    sf::Text t1(menuFont, greenPart, charSize);
    t1.setStyle(sf::Text::Bold);
    t1.setFillColor(d1Green());
    t1.setPosition({startX, y});
    target.draw(t1);

    sf::Text t2(menuFont, whitePart, charSize);
    t2.setStyle(sf::Text::Bold);
    t2.setFillColor(sf::Color::White);
    t2.setPosition({startX + w1, y});
    target.draw(t2);
}

void Renderer::drawScreenChrome(sf::RenderTarget& target,
                                const sf::Font& menuFont,
                                float w, float h,
                                const std::string& footerLeft,
                                const std::string& footerRight,
                                bool showTopRightBadge) {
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
        const float ssW = measureTextWidth(menuFont, "SECURE SYSTEM", 13, false);
        sf::Text ssTxt(menuFont, "SECURE SYSTEM", 13);
        ssTxt.setFillColor(sf::Color::White);
        ssTxt.setPosition({w - 58.f - ssW, 30.f});
        target.draw(ssTxt);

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
        sf::Text flTxt(menuFont, footerLeft, 13);
        flTxt.setFillColor(sf::Color::White);
        flTxt.setPosition({52.f, h - 41.f});
        target.draw(flTxt);
    }

    if (!footerRight.empty()) {
        const float frW = measureTextWidth(menuFont, footerRight, 13, false);
        sf::Text frTxt(menuFont, footerRight, 13);
        frTxt.setFillColor(d1GreenSubtle());
        frTxt.setPosition({w - 52.f - frW, h - 41.f});
        target.draw(frTxt);
    }
}

bool Renderer::isInside(float mx, float my, float x, float y, float w, float h) {
    return mx >= x && mx <= x + w && my >= y && my <= y + h;
}

} // namespace EscapeNetwork

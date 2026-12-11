// gui.cpp - CyberGuard console GUI (SFML 3.0). Owner: M4
//
// Design notes (so the look stays consistent):
//   * one 1600x900 logical canvas, letterboxed on resize
//   * palette: deep slate panels, teal brand accent, amber/red/gold for risk
//   * JetBrains Mono everywhere (bundled) - it is a console, the type says so
//   * everything is drawn from primitives (shapes + vertex arrays), no textures
#include "gui/gui.h"
#include "ds/queue.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>

// ---------------------------------------------------------------- palette
namespace {

const sf::Color COL_BG        ( 11,  17,  20);      // window background
const sf::Color COL_PANEL_TOP ( 22,  34,  42);      // panel gradient, top
const sf::Color COL_PANEL_BOT ( 15,  24,  30);      // panel gradient, bottom
const sf::Color COL_BORDER    ( 36,  54,  64);      // hairline borders
const sf::Color COL_GRID      ( 26,  41,  49);      // map dot grid
const sf::Color COL_NODE_FILL ( 19,  31,  38);      // node disc
const sf::Color COL_TEXT_HI   (228, 237, 241);
const sf::Color COL_TEXT_MID  (146, 166, 176);
const sf::Color COL_TEXT_DIM  ( 92, 114, 128);
const sf::Color COL_ACCENT    ( 72, 199, 180);      // teal brand accent
const sf::Color COL_ACCENT_DK ( 35, 112, 106);
const sf::Color COL_SAFE      ( 63, 191, 149);      // status: safe
const sf::Color COL_SUSP      (224, 161,  60);      // status: suspicious
const sf::Color COL_INF       (226,  87,  76);      // status: infected
const sf::Color COL_QUAR      (126, 143, 163);      // status: quarantined
const sf::Color COL_GOLD      (232, 196, 106);      // critical assets / path
const sf::Color COL_SEV_MED   (217, 199,  95);      // severity: medium

const float LOGICAL_W = 1600.f;
const float LOGICAL_H = 900.f;

// ------------------------------------------------------------ small utils

sf::Color withAlpha(sf::Color c, unsigned a) {
    c.a = static_cast<std::uint8_t>(a > 255 ? 255 : a);
    return c;
}

sf::Color statusColor(int status) {
    switch (status) {
        case STATUS_SAFE:        return COL_SAFE;
        case STATUS_SUSPICIOUS:  return COL_SUSP;
        case STATUS_INFECTED:    return COL_INF;
        case STATUS_QUARANTINED: return COL_QUAR;
        default:                 return COL_TEXT_MID;
    }
}

const char* statusName(int status) {
    switch (status) {
        case STATUS_SAFE:        return "SAFE";
        case STATUS_SUSPICIOUS:  return "SUSPICIOUS";
        case STATUS_INFECTED:    return "INFECTED";
        case STATUS_QUARANTINED: return "QUARANTINED";
        default:                 return "UNKNOWN";
    }
}

const char* alertTypeName(int type) {
    switch (type) {
        case ALERT_BLACKLIST: return "BLACKLIST";
        case ALERT_SUBNET:    return "SUBNET";
        case ALERT_PORTSCAN:  return "PORTSCAN";
        case ALERT_FLOOD:     return "FLOOD";
        default:              return "UNKNOWN";
    }
}

const char* severityShort(int severity) {
    switch (severity) {
        case SEV_CRITICAL: return "CRIT";
        case SEV_HIGH:     return "HIGH";
        case SEV_MEDIUM:   return "MED";
        default:           return "?";
    }
}

sf::Color severityColor(int severity) {
    switch (severity) {
        case SEV_CRITICAL: return COL_INF;
        case SEV_HIGH:     return COL_SUSP;
        case SEV_MEDIUM:   return COL_SEV_MED;
        default:           return COL_TEXT_MID;
    }
}

// Linear gradient quad (two triangles, vertex colours do the blending).
void drawGradient(sf::RenderTarget& t, sf::Vector2f pos, sf::Vector2f size,
                  sf::Color top, sf::Color bottom) {
    sf::Vertex v[6];
    v[0].position = pos;                            v[0].color = top;
    v[1].position = {pos.x + size.x, pos.y};        v[1].color = top;
    v[2].position = {pos.x, pos.y + size.y};        v[2].color = bottom;
    v[3].position = {pos.x + size.x, pos.y};        v[3].color = top;
    v[4].position = {pos.x + size.x, pos.y + size.y}; v[4].color = bottom;
    v[5].position = {pos.x, pos.y + size.y};        v[5].color = bottom;
    t.draw(v, 6, sf::PrimitiveType::Triangles);
}

// Line with real thickness (two triangles).
void drawThickLine(sf::RenderTarget& t, sf::Vector2f a, sf::Vector2f b,
                   float thickness, sf::Color color) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.001f) return;
    float nx = -dy / len * thickness * 0.5f;
    float ny =  dx / len * thickness * 0.5f;

    sf::Vertex v[6];
    v[0].position = {a.x + nx, a.y + ny}; v[0].color = color;
    v[1].position = {a.x - nx, a.y - ny}; v[1].color = color;
    v[2].position = {b.x + nx, b.y + ny}; v[2].color = color;
    v[3].position = {a.x - nx, a.y - ny}; v[3].color = color;
    v[4].position = {b.x - nx, b.y - ny}; v[4].color = color;
    v[5].position = {b.x + nx, b.y + ny}; v[5].color = color;
    t.draw(v, 6, sf::PrimitiveType::Triangles);
}

sf::Vector2f lerp2f(sf::Vector2f a, sf::Vector2f b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

// Plain text at a position (top-left of the glyphs).
void drawText(sf::RenderTarget& t, const sf::Font& font, const char* str,
              unsigned size, sf::Color color, sf::Vector2f pos,
              float letterSpacing = 1.f) {
    sf::Text txt(font, str, size);
    txt.setFillColor(color);
    txt.setPosition(pos);
    if (letterSpacing != 1.f) txt.setLetterSpacing(letterSpacing);
    t.draw(txt);
}

// Text centred on a point (used inside buttons, chips and nodes).
void drawTextCentered(sf::RenderTarget& t, const sf::Font& font, const char* str,
                      unsigned size, sf::Color color, sf::Vector2f center,
                      float letterSpacing = 1.f) {
    sf::Text txt(font, str, size);
    txt.setFillColor(color);
    if (letterSpacing != 1.f) txt.setLetterSpacing(letterSpacing);
    sf::FloatRect b = txt.getLocalBounds();
    txt.setPosition({center.x - b.position.x - b.size.x * 0.5f,
                     center.y - b.position.y - b.size.y * 0.5f});
    t.draw(txt);
}

// Text whose right edge lands on 'right'.
void drawTextRight(sf::RenderTarget& t, const sf::Font& font, const char* str,
                   unsigned size, sf::Color color, float right, float y,
                   float letterSpacing = 1.f) {
    sf::Text txt(font, str, size);
    txt.setFillColor(color);
    if (letterSpacing != 1.f) txt.setLetterSpacing(letterSpacing);
    sf::FloatRect b = txt.getLocalBounds();
    txt.setPosition({right - b.position.x - b.size.x, y});
    t.draw(txt);
}

// Panel: subtle vertical gradient + hairline border.
void drawPanel(sf::RenderTarget& t, sf::FloatRect r) {
    drawGradient(t, r.position, r.size, COL_PANEL_TOP, COL_PANEL_BOT);
    sf::Color edge = COL_BORDER;
    // four border lines
    drawThickLine(t, {r.position.x, r.position.y}, {r.position.x + r.size.x, r.position.y}, 1.f, edge);
    drawThickLine(t, {r.position.x, r.position.y + r.size.y - 1.f},
                       {r.position.x + r.size.x, r.position.y + r.size.y - 1.f}, 1.f, edge);
    drawThickLine(t, {r.position.x, r.position.y}, {r.position.x, r.position.y + r.size.y}, 1.f, edge);
    drawThickLine(t, {r.position.x + r.size.x - 1.f, r.position.y},
                       {r.position.x + r.size.x - 1.f, r.position.y + r.size.y}, 1.f, edge);
}

// Open a font from the bundled file, falling back to a Windows system font.
// Time: O(1)
bool openFont(sf::Font& f, const char* bundled, const char* fallback) {
    if (f.openFromFile(bundled)) return true;
    if (fallback != nullptr && f.openFromFile(fallback)) return true;
    return false;
}

// "MM:SS" from a seconds counter. out must hold >= 6 chars. Time: O(1)
void formatClock(float seconds, char* out) {
    int s = static_cast<int>(seconds);
    if (s < 0) s = 0;
    sprintf(out, "%02d:%02d", s / 60, s % 60);
}

} // namespace

// ------------------------------------------------------------------ layout

// Fills the fixed panel rectangles and places the nodes in BFS-depth columns
// so any network file lays out sensibly. Time: O(V + E)
void Gui::computeLayout() {
    mapRect    = sf::FloatRect({24.f, 100.f}, {984.f, 620.f});
    alertRect  = sf::FloatRect({1032.f, 100.f}, {544.f, 428.f});
    inspectRect= sf::FloatRect({1032.f, 544.f}, {544.f, 176.f});
    footerRect = sf::FloatRect({24.f, 744.f}, {1552.f, 132.f});

    const int n = graph->nodeCount();

    // BFS depth of every node starting from node 0
    int depth[MAX_NODES];
    for (int i = 0; i < MAX_NODES; i++) depth[i] = -1;
    Queue<int> q;
    if (n > 0) {
        depth[0] = 0;
        q.enqueue(0);
    }
    while (!q.isEmpty()) {
        int u = q.dequeue();
        for (const LinkedList<Edge>::Node* p = graph->neighbors(u).head();
             p != nullptr; p = p->next) {
            int v = p->data.to;
            if (depth[v] == -1) {
                depth[v] = depth[u] + 1;
                q.enqueue(v);
            }
        }
    }
    for (int i = 0; i < n; i++)            // disconnected leftovers -> column 0
        if (depth[i] == -1) depth[i] = 0;

    int maxDepth = 0;
    int maxRows = 1;
    for (int d = 0; d < n + 1; d++) {
        int rows = 0;
        for (int i = 0; i < n; i++) if (depth[i] == d) rows++;
        if (rows > 0 && d > maxDepth) maxDepth = d;
        if (rows > maxRows) maxRows = rows;
    }

    float areaX = mapRect.position.x + 80.f;
    float areaW = mapRect.size.x - 160.f;
    float areaY = mapRect.position.y + 96.f;
    float areaH = mapRect.size.y - 190.f;
    float colStep = (maxDepth > 0) ? areaW / maxDepth : 0.f;
    float rowStep = (maxRows > 1) ? areaH / (maxRows - 1) : 0.f;
    if (rowStep > 130.f) rowStep = 130.f;

    for (int d = 0; d <= maxDepth; d++) {
        int rows = 0;
        for (int i = 0; i < n; i++) if (depth[i] == d) rows++;
        int r = 0;
        for (int i = 0; i < n; i++) {
            if (depth[i] != d) continue;
            float x = areaX + d * colStep;
            float cy = areaY + areaH * 0.5f;
            float y = (rows > 1) ? cy + (r - (rows - 1) * 0.5f) * rowStep : cy;
            nodePos[i] = {x, y};
            r++;
        }
    }
}

// -------------------------------------------------------------------- init

// Loads fonts, zeroes the state and computes the layout. Time: O(V + E)
bool Gui::init(const Graph* network) {
    graph = network;
    if (graph == nullptr) return false;

    bool fontsOk = openFont(fontReg,  "assets/fonts/JetBrainsMono-Regular.ttf", "C:/Windows/Fonts/consola.ttf");
    bool medOk   = openFont(fontMed,  "assets/fonts/JetBrainsMono-Medium.ttf",  "C:/Windows/Fonts/consola.ttf");
    bool boldOk  = openFont(fontBold, "assets/fonts/JetBrainsMono-Bold.ttf",    "C:/Windows/Fonts/consolab.ttf");
    if (!fontsOk) return false;
    if (!medOk)  fontMed  = fontReg;   // fallback chain: worst case reuse regular
    if (!boldOk) fontBold = fontReg;

    stats = GuiStats();
    analysis = AttackAnalysis();
    hasAnalysis = false;
    analysisIncident = false;
    feedCount = 0;
    priorityCount = 0;
    hoveredNode = -1;
    selectedNode = -1;
    animTime = 0.f;
    toastCount = 0;
    cmdHead = 0;
    cmdCount = 0;
    reportRequest = false;
    mousePos = {-1000.f, -1000.f};
    mouseInside = false;
    for (int i = 0; i < MAX_NODES; i++) {
        nodeFlash[i] = 0.f;
        nodeFlashColor[i] = COL_INF;
    }

    computeLayout();

    // footer button cluster (right aligned)
    const float by = footerRect.position.y + 16.f;
    const float bh = 44.f;
    float x = footerRect.position.x + footerRect.size.x - 24.f;
    const float widths[5] = {140.f, 92.f, 176.f, 120.f, 172.f}; // pause, speed, quar, undo, report
    const int order[5] = {4, 3, 2, 1, 0};                        // placed right to left
    for (int k = 0; k < 5; k++) {
        int idx = order[k];
        x -= widths[idx];
        buttons[idx].rect = sf::FloatRect({x, by}, {widths[idx], bh});
        buttons[idx].action = idx;
        buttons[idx].enabled = true;
        buttons[idx].hover = false;
        x -= 10.f;
        if (idx == 2) x -= 16.f;   // extra gap between playback and actions
    }
    strcpy(buttons[0].label, "PAUSE");
    strcpy(buttons[1].label, "SPEED x2");
    strcpy(buttons[2].label, "QUARANTINE");
    strcpy(buttons[3].label, "UNDO");
    strcpy(buttons[4].label, "SAVE REPORT");

    return true;
}

// ------------------------------------------------------------------- input

// Translates a click into a command / selection. Time: O(1) (fixed widget count)
void Gui::handleClick() {
    // 1. buttons first (they sit on top of everything)
    for (int i = 0; i < 5; i++) {
        if (!buttons[i].enabled) continue;
        if (!buttons[i].rect.contains(mousePos)) continue;
        switch (buttons[i].action) {
            case 0: pushCommand(CMD_TOGGLE_PAUSE, 0); break;
            case 1: stats.speedIndex = (stats.speedIndex + 1) % 4; break;
            case 2: if (selectedNode >= 0) pushCommand(CMD_QUARANTINE, selectedNode); break;
            case 3: pushCommand(CMD_UNDO, 0); break;
            case 4: reportRequest = true; break;
        }
        return;
    }

    // 2. alert feed rows: clicking one focuses the attacked device
    for (int i = 0; i < feedCount; i++) {
        if (feedRow[i].contains(mousePos)) {
            if (feed[i].targetNode >= 0) selectNode(feed[i].targetNode);
            return;
        }
    }

    // 3. network nodes
    int best = -1;
    float bestD = 34.f * 34.f;
    for (int i = 0; i < graph->nodeCount(); i++) {
        float dx = mousePos.x - nodePos[i].x;
        float dy = mousePos.y - nodePos[i].y;
        float d = dx * dx + dy * dy;
        if (d < bestD) {
            bestD = d;
            best = i;
        }
    }
    if (best >= 0) {
        selectNode(best);
        return;
    }

    // 4. empty click: just drop the selection (the assessment stays visible)
    if (mapRect.contains(mousePos)) selectedNode = -1;
}

// Mouse events only - main.cpp owns the keyboard shortcuts.
// Time: O(1)
void Gui::handleEvent(const sf::Event& e, const sf::RenderWindow& window) {
    if (const auto* mm = e.getIf<sf::Event::MouseMoved>()) {
        mousePos = window.mapPixelToCoords(mm->position);
        mouseInside = true;
    }
    else if (e.is<sf::Event::MouseLeft>()) {
        mouseInside = false;
    }
    else if (const auto* mp = e.getIf<sf::Event::MouseButtonPressed>()) {
        if (mp->button == sf::Mouse::Button::Left) {
            mousePos = window.mapPixelToCoords(mp->position);
            handleClick();
        }
    }
}

void Gui::selectNode(int node) {
    selectedNode = node;
    pushCommand(CMD_SELECT_NODE, node);
}

void Gui::pushCommand(int type, int node) {
    if (cmdCount >= 8) return;             // queue full: drop (never happens in practice)
    int idx = (cmdHead + cmdCount) % 8;
    cmdQueue[idx].type = type;
    cmdQueue[idx].node = node;
    cmdCount++;
}

bool Gui::pollCommand(GuiCommand& out) {
    if (cmdCount == 0) return false;
    out = cmdQueue[cmdHead];
    cmdHead = (cmdHead + 1) % 8;
    cmdCount--;
    return true;
}

bool Gui::consumeReportRequest() {
    bool r = reportRequest;
    reportRequest = false;
    return r;
}

void Gui::setSpeedIndex(int idx) {
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    stats.speedIndex = idx;
}

// ------------------------------------------------------- engine -> GUI feed

// Newest alert at the top of the feed, flash the target node. Time: O(RECENT_ALERTS)
void Gui::pushAlert(const Alert& a) {
    for (int i = RECENT_ALERTS - 1; i > 0; i--) feed[i] = feed[i - 1];
    feed[0] = a;
    if (feedCount < RECENT_ALERTS) feedCount++;
    if (a.targetNode >= 0 && a.targetNode < MAX_NODES) {
        nodeFlash[a.targetNode] = 1.f;
        nodeFlashColor[a.targetNode] = severityColor(a.severity);
    }
}

// Top of the priority MinHeap, shown as compact chips. Time: O(1)
void Gui::setPriority(const Alert* top, int n) {
    priorityCount = 0;
    for (int i = 0; i < n && i < 3; i++) {
        priorityTop[i] = top[i];
        priorityCount++;
    }
}

void Gui::setAnalysis(const AttackAnalysis& a, bool incident) {
    analysis = a;
    hasAnalysis = true;
    analysisIncident = incident;
}

void Gui::clearAnalysis() {
    hasAnalysis = false;
    analysisIncident = false;
}

void Gui::toast(const char* msg) {
    if (toastCount == 3) {                  // drop the oldest
        for (int i = 0; i < 2; i++) toasts[i] = toasts[i + 1];
        toastCount = 2;
    }
    GuiToast& t = toasts[toastCount];
    snprintf(t.text, sizeof(t.text), "%s", msg);
    t.age = 0.f;
    toastCount++;
}

void Gui::setStats(const GuiStats& s) {
    stats = s;
}

// ----------------------------------------------------------------- update

// Per-frame bookkeeping: animation clock, hovers, button states. Time: O(V)
void Gui::update(float dt) {
    animTime += dt;

    for (int i = 0; i < MAX_NODES; i++) {
        if (nodeFlash[i] > 0.f) {
            nodeFlash[i] -= dt * 1.4f;
            if (nodeFlash[i] < 0.f) nodeFlash[i] = 0.f;
        }
    }
    for (int i = 0; i < toastCount; i++) toasts[i].age += dt;
    for (int i = 0; i < toastCount; i++) {
        if (toasts[i].age > 3.6f) {
            for (int k = i; k < toastCount - 1; k++) toasts[k] = toasts[k + 1];
            toastCount--;
            i--;
        }
    }

    // hover pick
    hoveredNode = -1;
    if (mouseInside) {
        float bestD = 34.f * 34.f;
        for (int i = 0; i < graph->nodeCount(); i++) {
            float dx = mousePos.x - nodePos[i].x;
            float dy = mousePos.y - nodePos[i].y;
            float d = dx * dx + dy * dy;
            if (d < bestD) {
                bestD = d;
                hoveredNode = i;
            }
        }
    }

    // button labels / states
    strcpy(buttons[0].label, stats.paused ? "RESUME" : "PAUSE");
    sprintf(buttons[1].label, "SPEED x%d", 1 << stats.speedIndex);
    buttons[2].enabled = (selectedNode >= 0) &&
                         (graph->getStatus(selectedNode) != STATUS_QUARANTINED);
    buttons[3].enabled = stats.undoAvailable;
    for (int i = 0; i < 5; i++)
        buttons[i].hover = mouseInside && buttons[i].enabled && buttons[i].rect.contains(mousePos);
}

// ------------------------------------------------------------------- draw

// Everything: header, map, feed, inspector, footer, toasts. Time: O(V + E)
void Gui::draw(sf::RenderWindow& window) {
    window.clear(COL_BG);
    drawHeader(window);
    drawMap(window);
    drawAlertPanel(window);
    drawInspector(window);
    drawFooter(window);
    drawToasts(window);
}

// Top chrome: brand, live clock, stream status. Time: O(1)
void Gui::drawHeader(sf::RenderWindow& window) {
    drawGradient(window, {0.f, 0.f}, {LOGICAL_W, 76.f}, COL_PANEL_TOP, COL_PANEL_BOT);
    drawThickLine(window, {0.f, 75.f}, {LOGICAL_W, 75.f}, 1.f, COL_BORDER);

    // shield mark
    sf::ConvexShape shield(5);
    shield.setPoint(0, {0.f, 2.f});
    shield.setPoint(1, {38.f, 2.f});
    shield.setPoint(2, {38.f, 22.f});
    shield.setPoint(3, {19.f, 46.f});
    shield.setPoint(4, {0.f, 22.f});
    shield.setPosition({28.f, 14.f});
    shield.setFillColor(withAlpha(COL_ACCENT, 30));
    shield.setOutlineColor(COL_ACCENT);
    shield.setOutlineThickness(2.f);
    window.draw(shield);

    drawText(window, fontBold, "CYBERGUARD", 24, COL_TEXT_HI, {82.f, 18.f}, 1.15f);
    drawThickLine(window, {312.f, 18.f}, {312.f, 58.f}, 1.f, COL_BORDER);
    drawText(window, fontMed, "NETWORK DEFENSE CONSOLE", 11, COL_ACCENT, {332.f, 28.f}, 1.6f);

    // right cluster: clock, speed chip, status pill
    char clockText[16];
    formatClock(stats.simTime, clockText);
    char clockLine[24];
    sprintf(clockLine, "T+ %s", clockText);
    drawTextRight(window, fontMed, clockLine, 19, COL_TEXT_HI, 1350.f, 22.f);

    // speed chip
    sf::FloatRect speedRect({1366.f, 22.f}, {56.f, 30.f});
    drawGradient(window, speedRect.position, speedRect.size, withAlpha(COL_ACCENT, 26), withAlpha(COL_ACCENT_DK, 26));
    char speedText[8];
    sprintf(speedText, "x%d", 1 << stats.speedIndex);
    drawTextCentered(window, fontMed, speedText, 12, COL_ACCENT,
                     {speedRect.position.x + speedRect.size.x * 0.5f,
                      speedRect.position.y + speedRect.size.y * 0.5f});

    // status pill
    sf::FloatRect pill({1436.f, 22.f}, {140.f, 30.f});
    sf::Color pillColor = stats.streaming ? (stats.paused ? COL_SUSP : COL_SAFE) : COL_TEXT_DIM;
    drawGradient(window, pill.position, pill.size, withAlpha(pillColor, 24), withAlpha(pillColor, 14));
    sf::CircleShape dot(4.f, 12);
    dot.setOrigin({4.f, 4.f});
    dot.setPosition({pill.position.x + 16.f, pill.position.y + 15.f});
    dot.setFillColor(pillColor);
    window.draw(dot);
    const char* pillText = !stats.streaming ? "COMPLETE" : (stats.paused ? "PAUSED" : "STREAMING");
    drawText(window, fontMed, pillText, 11, pillColor, {pill.position.x + 30.f, pill.position.y + 8.f}, 1.3f);
}

// The network map: grid, links, blast radius, path, devices. Time: O(V + E)
void Gui::drawMap(sf::RenderWindow& window) {
    drawPanel(window, mapRect);

    // title bar
    drawText(window, fontBold, "NETWORK TOPOLOGY", 12, COL_TEXT_HI,
             {mapRect.position.x + 20.f, mapRect.position.y + 14.f}, 1.3f);
    char meta[64];
    sprintf(meta, "%d DEVICES / %d LINKS", graph->nodeCount(), graph->edgeCount());
    drawTextRight(window, fontReg, meta, 10, COL_TEXT_DIM,
                  mapRect.position.x + mapRect.size.x - 20.f, mapRect.position.y + 16.f, 1.2f);

    // dotted grid
    {
        int cols = static_cast<int>(mapRect.size.x / 26.f);
        int rows = static_cast<int>(mapRect.size.y / 26.f);
        sf::VertexArray dots(sf::PrimitiveType::Points);
        for (int r = 1; r < rows; r++) {
            for (int c = 1; c < cols; c++) {
                sf::Vertex v;
                v.position = {mapRect.position.x + c * 26.f, mapRect.position.y + r * 26.f};
                v.color = COL_GRID;
                dots.append(v);
            }
        }
        window.draw(dots);
    }

    const int n = graph->nodeCount();

    // links (drawn once per undirected edge)
    for (int u = 0; u < n; u++) {
        for (const LinkedList<Edge>::Node* p = graph->neighbors(u).head();
             p != nullptr; p = p->next) {
            int v = p->data.to;
            if (v <= u) continue;
            sf::Vector2f a = nodePos[u];
            sf::Vector2f b = nodePos[v];
            drawThickLine(window, a, b, 2.f, withAlpha(COL_BORDER, 200));

            // risk weight on the link
            char wtxt[8];
            sprintf(wtxt, "%d", p->data.weight);
            sf::Vector2f mid = lerp2f(a, b, 0.5f);
            drawTextCentered(window, fontReg, wtxt, 9, COL_TEXT_DIM, {mid.x, mid.y - 12.f});
        }
    }

    // blast radius halos (BFS result)
    if (hasAnalysis) {
        for (int i = 0; i < analysis.reachCount; i++) {
            int id = analysis.reach[i];
            if (id < 0 || id >= n) continue;
            sf::CircleShape halo(34.f, 26);
            halo.setOrigin({34.f, 34.f});
            halo.setPosition(nodePos[id]);
            halo.setFillColor(withAlpha(COL_ACCENT, 22));
            window.draw(halo);
        }
        if (analysis.source >= 0 && analysis.source < n) {
            sf::CircleShape halo(38.f, 26);
            halo.setOrigin({38.f, 38.f});
            halo.setPosition(nodePos[analysis.source]);
            halo.setFillColor(withAlpha(analysisIncident ? COL_INF : COL_ACCENT, 30));
            window.draw(halo);
        }
    }

    // cheapest path to the critical asset (Dijkstra result), with flowing dashes
    if (hasAnalysis && analysis.pathLen > 1) {
        for (int i = 0; i + 1 < analysis.pathLen; i++) {
            int u = analysis.path[i];
            int v = analysis.path[i + 1];
            if (u < 0 || u >= n || v < 0 || v >= n) continue;
            sf::Vector2f a = nodePos[u];
            sf::Vector2f b = nodePos[v];
            drawThickLine(window, a, b, 5.f, withAlpha(COL_GOLD, 60));

            float len = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
            float phase = std::fmod(animTime * 55.f, 22.f);
            for (float s = -phase; s < len; s += 22.f) {
                float s0 = (s < 0.f) ? 0.f : s;
                float s1 = s + 12.f;
                if (s1 > len) s1 = len;
                if (s1 > s0)
                    drawThickLine(window, lerp2f(a, b, s0 / len), lerp2f(a, b, s1 / len),
                                  2.5f, COL_GOLD);
            }
        }
    }

    // hop badges from the BFS distances
    if (hasAnalysis) {
        for (int i = 0; i < analysis.reachCount; i++) {
            int id = analysis.reach[i];
            if (id < 0 || id >= n) continue;
            sf::FloatRect chip({nodePos[id].x + 22.f, nodePos[id].y - 36.f}, {22.f, 16.f});
            drawGradient(window, chip.position, chip.size, withAlpha(COL_ACCENT_DK, 190), withAlpha(COL_ACCENT_DK, 150));
            char hop[8];
            sprintf(hop, "%d", analysis.hops[i]);
            drawTextCentered(window, fontReg, hop, 9, COL_TEXT_HI,
                             {chip.position.x + chip.size.x * 0.5f,
                              chip.position.y + chip.size.y * 0.5f});
        }
    }

    // devices
    for (int i = 0; i < n; i++) {
        const DeviceInfo& dev = graph->node(i);
        int status = dev.status;
        sf::Vector2f pos = nodePos[i];
        sf::Color sColor = statusColor(status);

        // breathing ring for devices under stress
        if (status == STATUS_INFECTED || status == STATUS_SUSPICIOUS) {
            float speed = (status == STATUS_INFECTED) ? 3.2f : 1.8f;
            float pulse = 0.5f + 0.5f * std::sin(animTime * speed + i * 0.7f);
            float r = 30.f + 5.f * pulse;
            sf::CircleShape glow(r, 26);
            glow.setOrigin({r, r});
            glow.setPosition(pos);
            glow.setFillColor(withAlpha(sColor, static_cast<unsigned>(35 + 55 * pulse)));
            window.draw(glow);
        }

        // disc + status ring
        sf::CircleShape body(26.f, 28);
        body.setOrigin({26.f, 26.f});
        body.setPosition(pos);
        body.setFillColor(COL_NODE_FILL);
        sf::Color ring = sColor;
        if (status == STATUS_QUARANTINED) ring = withAlpha(sColor, 170);
        body.setOutlineColor(ring);
        body.setOutlineThickness(2.5f);
        window.draw(body);

        // quarantined: hatch it out
        if (status == STATUS_QUARANTINED) {
            drawThickLine(window, {pos.x - 14.f, pos.y - 14.f}, {pos.x + 14.f, pos.y + 14.f}, 2.5f, withAlpha(COL_QUAR, 190));
            drawThickLine(window, {pos.x + 14.f, pos.y - 14.f}, {pos.x - 14.f, pos.y + 14.f}, 2.5f, withAlpha(COL_QUAR, 190));
        }

        // critical asset marker (gold diamond above the node)
        if (dev.critical) {
            sf::ConvexShape diamond(4);
            diamond.setPoint(0, {0.f, -8.f});
            diamond.setPoint(1, {8.f, 0.f});
            diamond.setPoint(2, {0.f, 8.f});
            diamond.setPoint(3, {-8.f, 0.f});
            diamond.setPosition({pos.x, pos.y - 42.f});
            diamond.setFillColor(COL_GOLD);
            window.draw(diamond);
        }

        // alert flash: expanding ring in the severity colour
        if (nodeFlash[i] > 0.f) {
            float f = nodeFlash[i];
            float r = 26.f + 46.f * (1.f - f);
            sf::CircleShape flash(r, 26);
            flash.setOrigin({r, r});
            flash.setPosition(pos);
            flash.setFillColor(sf::Color::Transparent);
            flash.setOutlineColor(withAlpha(nodeFlashColor[i], static_cast<unsigned>(160 * f)));
            flash.setOutlineThickness(2.f);
            window.draw(flash);
        }

        // hover / selection affordances
        if (hoveredNode == i && selectedNode != i) {
            sf::CircleShape hover(31.f, 26);
            hover.setOrigin({31.f, 31.f});
            hover.setPosition(pos);
            hover.setFillColor(sf::Color::Transparent);
            hover.setOutlineColor(withAlpha(COL_TEXT_MID, 120));
            hover.setOutlineThickness(1.5f);
            window.draw(hover);
        }
        if (selectedNode == i) {
            const float c = 36.f;   // bracket arm length
            const float o = 34.f;   // bracket offset
            sf::Color bc = COL_TEXT_HI;
            drawThickLine(window, {pos.x - o, pos.y - o + c}, {pos.x - o, pos.y - o}, 2.f, bc);
            drawThickLine(window, {pos.x - o, pos.y - o}, {pos.x - o + c, pos.y - o}, 2.f, bc);
            drawThickLine(window, {pos.x + o - c, pos.y - o}, {pos.x + o, pos.y - o}, 2.f, bc);
            drawThickLine(window, {pos.x + o, pos.y - o}, {pos.x + o, pos.y - o + c}, 2.f, bc);
            drawThickLine(window, {pos.x - o, pos.y + o - c}, {pos.x - o, pos.y + o}, 2.f, bc);
            drawThickLine(window, {pos.x - o, pos.y + o}, {pos.x - o + c, pos.y + o}, 2.f, bc);
            drawThickLine(window, {pos.x + o - c, pos.y + o}, {pos.x + o, pos.y + o}, 2.f, bc);
            drawThickLine(window, {pos.x + o, pos.y + o - c}, {pos.x + o, pos.y + o}, 2.f, bc);
        }

        // id in the disc, name + ip under it
        char idText[8];
        sprintf(idText, "%d", i);
        drawTextCentered(window, fontBold, idText, 14, sColor, {pos.x, pos.y - 1.f});
        sf::Color nameColor = (status == STATUS_QUARANTINED) ? COL_TEXT_DIM : COL_TEXT_HI;
        drawTextCentered(window, fontMed, dev.name, 12, nameColor, {pos.x, pos.y + 36.f});
        char ipText[16];
        ipToString(dev.ip, ipText);
        drawTextCentered(window, fontReg, ipText, 10, COL_TEXT_DIM, {pos.x, pos.y + 52.f});
    }

    // legend
    {
        float lx = mapRect.position.x + 20.f;
        float ly = mapRect.position.y + mapRect.size.y - 26.f;
        struct LegendItem { sf::Color color; const char* text; bool diamond; };
        const LegendItem items[6] = {
            {COL_SAFE,  "SAFE",        false},
            {COL_SUSP,  "SUSPICIOUS",  false},
            {COL_INF,   "INFECTED",    false},
            {COL_QUAR,  "QUARANTINED", false},
            {COL_GOLD,  "CRITICAL ASSET", true},
            {COL_BORDER,"LINK (RISK)", false},
        };
        for (int i = 0; i < 6; i++) {
            float x = lx + i * 158.f;
            if (items[i].diamond) {
                sf::ConvexShape d(4);
                d.setPoint(0, {0.f, -5.f});
                d.setPoint(1, {5.f, 0.f});
                d.setPoint(2, {0.f, 5.f});
                d.setPoint(3, {-5.f, 0.f});
                d.setPosition({x + 5.f, ly + 6.f});
                d.setFillColor(items[i].color);
                window.draw(d);
            } else {
                sf::CircleShape dot(5.f, 12);
                dot.setOrigin({5.f, 5.f});
                dot.setPosition({x + 5.f, ly + 6.f});
                dot.setFillColor(items[i].color);
                window.draw(dot);
            }
            drawText(window, fontReg, items[i].text, 9, COL_TEXT_DIM, {x + 16.f, ly}, 1.2f);
        }
    }
}

// Alert feed: priority chips (MinHeap top) + the last RECENT_ALERTS alerts.
// Time: O(RECENT_ALERTS)
void Gui::drawAlertPanel(sf::RenderWindow& window) {
    drawPanel(window, alertRect);
    drawText(window, fontBold, "ALERT FEED", 12, COL_TEXT_HI,
             {alertRect.position.x + 20.f, alertRect.position.y + 14.f}, 1.3f);
    char count[24];
    sprintf(count, "%d RAISED", stats.alertCount);
    drawTextRight(window, fontReg, count, 10, COL_TEXT_DIM,
                  alertRect.position.x + alertRect.size.x - 20.f,
                  alertRect.position.y + 16.f, 1.2f);

    // priority strip
    drawText(window, fontReg, "THREAT QUEUE", 9, COL_TEXT_DIM,
             {alertRect.position.x + 20.f, alertRect.position.y + 42.f}, 1.3f);
    for (int i = 0; i < priorityCount; i++) {
        float x = alertRect.position.x + 20.f + i * 170.f;
        sf::FloatRect chip({x, alertRect.position.y + 56.f}, {162.f, 24.f});
        sf::Color sc = severityColor(priorityTop[i].severity);
        drawGradient(window, chip.position, chip.size, withAlpha(sc, 30), withAlpha(sc, 18));
        sf::CircleShape dot(4.f, 12);
        dot.setOrigin({4.f, 4.f});
        dot.setPosition({chip.position.x + 11.f, chip.position.y + 12.f});
        dot.setFillColor(sc);
        window.draw(dot);
        char ipText[16];
        ipToString(priorityTop[i].srcIP, ipText);
        drawText(window, fontReg, ipText, 10, COL_TEXT_HI, {chip.position.x + 21.f, chip.position.y + 5.f});
        drawTextRight(window, fontReg, severityShort(priorityTop[i].severity), 9, sc,
                      chip.position.x + chip.size.x - 10.f, chip.position.y + 6.f, 1.1f);
    }

    // feed rows (newest first)
    for (int i = 0; i < feedCount; i++) {
        float y = alertRect.position.y + 94.f + i * 38.f;
        sf::FloatRect row({alertRect.position.x + 16.f, y}, {alertRect.size.x - 32.f, 36.f});
        feedRow[i] = row;

        bool hot = row.contains(mousePos);
        sf::Color bg = hot ? withAlpha(COL_ACCENT, 16) : withAlpha(COL_TEXT_HI, 8);
        drawGradient(window, row.position, row.size, bg, withAlpha(bg, 8));

        sf::Color sc = severityColor(feed[i].severity);
        drawThickLine(window, {row.position.x + 1.f, row.position.y + 4.f},
                             {row.position.x + 1.f, row.position.y + row.size.y - 4.f}, 3.f, sc);

        sf::FloatRect sevChip({row.position.x + 12.f, row.position.y + 8.f}, {52.f, 20.f});
        drawGradient(window, sevChip.position, sevChip.size, withAlpha(sc, 34), withAlpha(sc, 22));
        drawTextCentered(window, fontMed, severityShort(feed[i].severity), 9, sc,
                         {sevChip.position.x + sevChip.size.x * 0.5f,
                          sevChip.position.y + sevChip.size.y * 0.5f}, 1.1f);

        drawText(window, fontMed, alertTypeName(feed[i].type), 10, COL_TEXT_MID,
                 {row.position.x + 74.f, row.position.y + 11.f}, 1.1f);

        char ipText[16];
        ipToString(feed[i].srcIP, ipText);
        drawText(window, fontReg, ipText, 11, COL_TEXT_HI, {row.position.x + 152.f, row.position.y + 10.f});

        char target[40];
        if (feed[i].targetNode >= 0 && feed[i].targetNode < graph->nodeCount())
            sprintf(target, "-> %s", graph->node(feed[i].targetNode).name);
        else
            sprintf(target, "-> unknown");
        drawText(window, fontReg, target, 10, COL_TEXT_MID, {row.position.x + 262.f, row.position.y + 11.f});

        char tText[16];
        sprintf(tText, "t=%d", feed[i].time);
        drawTextRight(window, fontReg, tText, 9, COL_TEXT_DIM,
                      row.position.x + row.size.x - 12.f, row.position.y + 12.f);
    }

    if (feedCount == 0) {
        drawText(window, fontReg, "waiting for the capture to produce alerts...",
                 11, COL_TEXT_DIM, {alertRect.position.x + 20.f, alertRect.position.y + 100.f});
    }
}

// Inspector: selected device + current impact assessment. Time: O(V)
void Gui::drawInspector(sf::RenderWindow& window) {
    drawPanel(window, inspectRect);
    drawText(window, fontBold, "INSPECTOR", 12, COL_TEXT_HI,
             {inspectRect.position.x + 20.f, inspectRect.position.y + 14.f}, 1.3f);

    float x = inspectRect.position.x + 20.f;
    float y = inspectRect.position.y + 44.f;

    if (selectedNode >= 0 && selectedNode < graph->nodeCount()) {
        const DeviceInfo& dev = graph->node(selectedNode);
        drawText(window, fontBold, dev.name, 16, COL_TEXT_HI, {x, y});

        char line[128];
        char ipText[16];
        ipToString(dev.ip, ipText);
        sprintf(line, "ID %d  IP %s  LINKS %d  %s",
                selectedNode, ipText, graph->neighbors(selectedNode).size(),
                dev.critical ? "CRITICAL ASSET" : "STANDARD DEVICE");
        drawText(window, fontReg, line, 11, dev.critical ? COL_GOLD : COL_TEXT_MID, {x, y + 26.f});

        // status pill on the right
        sf::Color sc = statusColor(dev.status);
        sf::FloatRect pill({inspectRect.position.x + inspectRect.size.x - 140.f, y - 2.f}, {120.f, 24.f});
        drawGradient(window, pill.position, pill.size, withAlpha(sc, 30), withAlpha(sc, 18));
        drawTextCentered(window, fontMed, statusName(dev.status), 10, sc,
                         {pill.position.x + pill.size.x * 0.5f,
                          pill.position.y + pill.size.y * 0.5f}, 1.1f);

        if (hasAnalysis && analysis.source == selectedNode) {
            char impact[128];
            sprintf(impact, "%s: %d nodes in blast radius (hops 1-%d)",
                    analysisIncident ? "ACTIVE INCIDENT" : "IMPACT ASSESSMENT",
                    analysis.reachCount,
                    analysis.reachCount > 0 ? analysis.hops[analysis.reachCount - 1] : 0);
            drawText(window, fontMed, impact, 11, analysisIncident ? COL_INF : COL_ACCENT, {x, y + 52.f});

            char path[128];
            if (analysis.criticalNode >= 0) {
                sprintf(path, "PATH TO %s: %d HOPS, RISK COST %d  -  CRITICAL AT RISK: %s",
                        graph->node(analysis.criticalNode).name,
                        analysis.pathLen - 1, analysis.pathCost,
                        analysis.criticalReachable ? "YES" : "CONTAINED");
                drawText(window, fontReg, path, 10, COL_TEXT_MID, {x, y + 74.f});
            } else {
                sprintf(path, "NO CRITICAL ASSET REACHABLE - CONTAINED");
                drawText(window, fontReg, path, 10, COL_SAFE, {x, y + 74.f});
            }
        } else {
            drawText(window, fontReg, "QUARANTINE isolates this device from the graph.",
                     10, COL_TEXT_DIM, {x, y + 52.f});
        }
    } else {
        drawText(window, fontMed, "NO DEVICE SELECTED", 13, COL_TEXT_DIM, {x, y});

        int safe = 0, susp = 0, inf = 0, quar = 0;
        for (int i = 0; i < graph->nodeCount(); i++) {
            switch (graph->getStatus(i)) {
                case STATUS_SAFE: safe++; break;
                case STATUS_SUSPICIOUS: susp++; break;
                case STATUS_INFECTED: inf++; break;
                case STATUS_QUARANTINED: quar++; break;
            }
        }
        char line[128];
        int crit = 0;
        for (int i = 0; i < graph->nodeCount(); i++) if (graph->node(i).critical) crit++;
        sprintf(line, "%d DEVICES  %d LINKS  %d CRITICAL  BLACKLIST %d",
                graph->nodeCount(), graph->edgeCount(), crit, stats.blacklistCount);
        drawText(window, fontReg, line, 11, COL_TEXT_MID, {x, y + 26.f});

        sprintf(line, "SAFE %d   SUSPICIOUS %d   INFECTED %d   QUARANTINED %d",
                safe, susp, inf, quar);
        drawText(window, fontReg, line, 11, COL_TEXT_MID, {x, y + 48.f});

        drawText(window, fontReg, "Click a device in the map to inspect it.",
                 10, COL_TEXT_DIM, {x, y + 74.f});
    }
}

// Footer: playback + response buttons, progress, hints. Time: O(1)
void Gui::drawFooter(sf::RenderWindow& window) {
    drawPanel(window, footerRect);

    // status line
    char clockText[16];
    formatClock(stats.simTime, clockText);
    const char* mode = !stats.streaming ? "CAPTURE COMPLETE" : (stats.paused ? "PAUSED" : "STREAMING");
    char status[128];
    sprintf(status, "%s   T+ %s   ENTRIES %d/%d   ALERTS %d",
            mode, clockText, stats.logsDone, stats.logsTotal, stats.alertCount);
    drawText(window, fontMed, status, 12, COL_TEXT_MID,
             {footerRect.position.x + 24.f, footerRect.position.y + 26.f}, 1.1f);

    // progress bar
    sf::FloatRect bar({footerRect.position.x + 24.f, footerRect.position.y + 56.f}, {560.f, 6.f});
    drawGradient(window, bar.position, bar.size, withAlpha(COL_TEXT_HI, 14), withAlpha(COL_TEXT_HI, 8));
    float frac = (stats.logsTotal > 0) ? static_cast<float>(stats.logsDone) / stats.logsTotal : 0.f;
    if (frac > 1.f) frac = 1.f;
    if (frac > 0.f)
        drawGradient(window, bar.position, {bar.size.x * frac, bar.size.y}, COL_ACCENT, COL_ACCENT_DK);

    // buttons
    for (int i = 0; i < 5; i++) {
        const GuiButton& b = buttons[i];
        sf::Color top, bottom, labelColor, borderColor;
        if (!b.enabled) {
            top = withAlpha(COL_TEXT_HI, 6);
            bottom = withAlpha(COL_TEXT_HI, 3);
            labelColor = withAlpha(COL_TEXT_DIM, 120);
            borderColor = withAlpha(COL_BORDER, 90);
        } else if (b.hover) {
            top = withAlpha(COL_ACCENT, 34);
            bottom = withAlpha(COL_ACCENT_DK, 30);
            labelColor = COL_ACCENT;
            borderColor = COL_ACCENT;
        } else {
            top = withAlpha(COL_TEXT_HI, 14);
            bottom = withAlpha(COL_TEXT_HI, 8);
            labelColor = COL_TEXT_HI;
            borderColor = COL_BORDER;
        }
        drawGradient(window, b.rect.position, b.rect.size, top, bottom);
        // border
        drawThickLine(window, b.rect.position, {b.rect.position.x + b.rect.size.x, b.rect.position.y}, 1.f, borderColor);
        drawThickLine(window, {b.rect.position.x, b.rect.position.y + b.rect.size.y - 1.f},
                             {b.rect.position.x + b.rect.size.x, b.rect.position.y + b.rect.size.y - 1.f}, 1.f, borderColor);
        drawThickLine(window, b.rect.position, {b.rect.position.x, b.rect.position.y + b.rect.size.y}, 1.f, borderColor);
        drawThickLine(window, {b.rect.position.x + b.rect.size.x - 1.f, b.rect.position.y},
                             {b.rect.position.x + b.rect.size.x - 1.f, b.rect.position.y + b.rect.size.y}, 1.f, borderColor);
        drawTextCentered(window, fontMed, b.label, 12, labelColor,
                         {b.rect.position.x + b.rect.size.x * 0.5f,
                          b.rect.position.y + b.rect.size.y * 0.5f}, 1.15f);
    }

    // hints
    drawText(window, fontReg,
             "SPACE pause   1-4 speed   Q quarantine   U undo   R save report   ESC quit",
             10, COL_TEXT_DIM, {footerRect.position.x + 24.f, footerRect.position.y + 92.f}, 1.1f);
    drawTextRight(window, fontReg, "report -> data/report.txt", 10, COL_TEXT_DIM,
                  footerRect.position.x + footerRect.size.x - 24.f,
                  footerRect.position.y + 92.f, 1.1f);
}

// Floating messages over the map. Time: O(1) (max 3 toasts)
void Gui::drawToasts(sf::RenderWindow& window) {
    for (int i = 0; i < toastCount; i++) {
        const GuiToast& t = toasts[i];
        float alpha = 1.f;
        if (t.age > 3.0f) alpha = (3.6f - t.age) / 0.6f;
        if (alpha < 0.f) alpha = 0.f;

        float w = 28.f + std::strlen(t.text) * 7.2f;
        float y = mapRect.position.y + mapRect.size.y - 74.f - i * 46.f;
        sf::FloatRect box({mapRect.position.x + 20.f, y}, {w, 36.f});
        drawGradient(window, box.position, box.size,
                     withAlpha(COL_PANEL_TOP, static_cast<unsigned>(225 * alpha)),
                     withAlpha(COL_PANEL_BOT, static_cast<unsigned>(225 * alpha)));
        drawThickLine(window, {box.position.x + 1.f, box.position.y + 4.f},
                             {box.position.x + 1.f, box.position.y + box.size.y - 4.f}, 3.f,
                             withAlpha(COL_ACCENT, static_cast<unsigned>(220 * alpha)));
        drawText(window, fontMed, t.text, 11,
                 withAlpha(COL_TEXT_HI, static_cast<unsigned>(235 * alpha)),
                 {box.position.x + 14.f, box.position.y + 10.f});
    }
}

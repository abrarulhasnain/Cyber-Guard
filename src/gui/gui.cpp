// gui.cpp - CyberGuard console GUI (SFML 3.0). Owner: M4
//
// Visual language (matches the team's SFML game work):
//   * deep-space navy gradient + drifting twinkling stars
//   * bold glowing type with outlines, floating title wobble
//   * particle bursts + white flash + screen shake on alerts
//   * travelling packets on the network links (the map feels alive)
//   * banners that scale in, buttons that light up white on hover
//   * boot splash: CYBERGUARD scales in over the starfield
#include "gui/gui.h"
#include "ds/queue.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>

// ---------------------------------------------------------------- palette
namespace {

const sf::Color COL_BG_TOP   ( 13,  17,  40);      // space navy, top
const sf::Color COL_BG_BOT   (  7,   9,  24);      // space navy, bottom
const sf::Color COL_PANEL    ( 18,  23,  54, 235); // panel fill
const sf::Color COL_PANEL_HI ( 26,  33,  72, 235); // panel fill, lighter
const sf::Color COL_EDGE     ( 46,  60, 110);      // default panel edge
const sf::Color COL_WHITE    (235, 242, 255);
const sf::Color COL_TEXT_DIM (130, 146, 180);
const sf::Color COL_CYAN     (  0, 229, 255);      // brand / accent
const sf::Color COL_TEAL     ( 35, 210, 190);
const sf::Color COL_GOLD     (255, 205,  60);
const sf::Color COL_RED      (255,  75,  75);
const sf::Color COL_GREEN    ( 60, 235, 130);
const sf::Color COL_ORANGE   (255, 150,  60);
const sf::Color COL_SLATE    (150, 175, 215);      // quarantined
const sf::Color COL_INK      ( 10,  12,  30);      // dark text on bright fills

const float LOGICAL_W = 1600.f;
const float LOGICAL_H = 900.f;

// ------------------------------------------------------------ small utils

sf::Color withAlpha(sf::Color c, unsigned a) {
    c.a = static_cast<std::uint8_t>(a > 255 ? 255 : a);
    return c;
}

sf::Color statusColor(int status) {
    switch (status) {
        case STATUS_SAFE:        return COL_GREEN;
        case STATUS_SUSPICIOUS:  return COL_GOLD;
        case STATUS_INFECTED:    return COL_RED;
        case STATUS_QUARANTINED: return COL_SLATE;
        default:                 return COL_WHITE;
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
        case SEV_CRITICAL: return "CRITICAL";
        case SEV_HIGH:     return "HIGH";
        case SEV_MEDIUM:   return "MEDIUM";
        default:           return "?";
    }
}

sf::Color severityColor(int severity) {
    switch (severity) {
        case SEV_CRITICAL: return COL_RED;
        case SEV_HIGH:     return COL_ORANGE;
        case SEV_MEDIUM:   return COL_GOLD;
        default:           return COL_WHITE;
    }
}

// Linear gradient quad (two triangles, vertex colours blend for free).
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

// Text with a coloured glow ring (drawn as a thick outline pass first).
void drawGlowText(sf::RenderTarget& t, const sf::Font& font, const char* str,
                  unsigned size, sf::Color color, sf::Vector2f pos,
                  sf::Color glow, float glowThickness = 4.f,
                  float letterSpacing = 1.f) {
    sf::Text txt(font, str, size);
    if (letterSpacing != 1.f) txt.setLetterSpacing(letterSpacing);
    txt.setPosition(pos);
    txt.setFillColor(glow);
    txt.setOutlineColor(glow);
    txt.setOutlineThickness(glowThickness);
    t.draw(txt);
    txt.setFillColor(color);
    txt.setOutlineThickness(0.f);
    t.draw(txt);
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

// Text centred on a point.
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

// Text centred on a point with glow.
void drawGlowCentered(sf::RenderTarget& t, const sf::Font& font, const char* str,
                      unsigned size, sf::Color color, sf::Vector2f center,
                      sf::Color glow, float glowThickness = 4.f,
                      float letterSpacing = 1.f) {
    sf::Text txt(font, str, size);
    if (letterSpacing != 1.f) txt.setLetterSpacing(letterSpacing);
    sf::FloatRect b = txt.getLocalBounds();
    txt.setPosition({center.x - b.position.x - b.size.x * 0.5f,
                     center.y - b.position.y - b.size.y * 0.5f});
    txt.setFillColor(glow);
    txt.setOutlineColor(glow);
    txt.setOutlineThickness(glowThickness);
    t.draw(txt);
    txt.setFillColor(color);
    txt.setOutlineThickness(0.f);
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

// Panel: navy fill, glowing edge (two passes: soft glow + crisp border).
void drawPanel(sf::RenderTarget& t, sf::FloatRect r, sf::Color edge) {
    drawGradient(t, r.position, r.size, COL_PANEL_HI, COL_PANEL);

    // soft outer glow
    sf::RectangleShape glow(r.size);
    glow.setPosition(r.position);
    glow.setFillColor(sf::Color::Transparent);
    glow.setOutlineColor(withAlpha(edge, 26));
    glow.setOutlineThickness(6.f);
    t.draw(glow);

    // crisp border
    sf::RectangleShape border(r.size);
    border.setPosition(r.position);
    border.setFillColor(sf::Color::Transparent);
    border.setOutlineColor(withAlpha(edge, 160));
    border.setOutlineThickness(1.5f);
    t.draw(border);
}

// Open a font from the bundled file, falling back to a Windows system font.
bool openFont(sf::Font& f, const char* bundled, const char* fallback) {
    if (f.openFromFile(bundled)) return true;
    if (fallback != nullptr && f.openFromFile(fallback)) return true;
    return false;
}

// "MM:SS" from a seconds counter. out must hold >= 6 chars.
void formatClock(float seconds, char* out) {
    int s = static_cast<int>(seconds);
    if (s < 0) s = 0;
    sprintf(out, "%02d:%02d", s / 60, s % 60);
}

// Ease-out cubic for banner / boot scale-ins.
float easeOut(float x) {
    if (x < 0.f) x = 0.f;
    if (x > 1.f) x = 1.f;
    return 1.f - (1.f - x) * (1.f - x) * (1.f - x);
}

// Small random float in [-1, 1].
float randf() {
    return (static_cast<float>(rand() % 2001) - 1000.f) / 1000.f;
}

} // namespace

// ------------------------------------------------------------------ layout

// Fills the panel rectangles and places nodes in BFS-depth columns.
// Time: O(V + E)
void Gui::computeLayout() {
    mapRect    = sf::FloatRect({24.f, 120.f}, {984.f, 620.f});
    alertRect  = sf::FloatRect({1032.f, 120.f}, {544.f, 404.f});
    inspectRect= sf::FloatRect({1032.f, 540.f}, {544.f, 200.f});
    footerRect = sf::FloatRect({24.f, 764.f}, {1552.f, 112.f});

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

    float areaX = mapRect.position.x + 76.f;
    float areaW = mapRect.size.x - 152.f;
    float areaY = mapRect.position.y + 92.f;
    float areaH = mapRect.size.y - 176.f;
    float colStep = (maxDepth > 0) ? areaW / maxDepth : 0.f;
    float rowStep = (maxRows > 1) ? areaH / (maxRows - 1) : 0.f;
    if (rowStep > 132.f) rowStep = 132.f;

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

// Loads fonts, zeroes the state, seeds the starfield. Time: O(V + E)
bool Gui::init(const Graph* network) {
    graph = network;
    if (graph == nullptr) return false;

    bool fontsOk = openFont(fontReg,  "assets/fonts/JetBrainsMono-Regular.ttf", "C:/Windows/Fonts/consola.ttf");
    bool medOk   = openFont(fontMed,  "assets/fonts/JetBrainsMono-Medium.ttf",  "C:/Windows/Fonts/consola.ttf");
    bool boldOk  = openFont(fontBold, "assets/fonts/JetBrainsMono-Bold.ttf",    "C:/Windows/Fonts/consolab.ttf");
    if (!fontsOk) return false;
    if (!medOk)  fontMed  = fontReg;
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
    bgPulse = 0.f;
    titleFloat = 0.f;
    bootTime = 0.f;
    screenFlash = 0.f;
    shakeTime = 0.f;
    shakeX = 0.f;
    shakeY = 0.f;
    particleCount = 0;
    packetCount = 0;
    packetTimer = 0.f;
    toastCount = 0;
    cmdHead = 0;
    cmdCount = 0;
    reportRequest = false;
    mousePos = {-1000.f, -1000.f};
    mouseInside = false;
    srand(1337);                       // fixed seed: same starfield every run
    for (int i = 0; i < MAX_NODES; i++) {
        nodeFlash[i] = 0.f;
        nodeFlashColor[i] = COL_RED;
    }
    for (int i = 0; i < RECENT_ALERTS; i++) feedAnim[i] = 0.f;

    // starfield
    for (int i = 0; i < 90; i++) {
        stars[i].x = static_cast<float>(rand() % 1600);
        stars[i].y = static_cast<float>(rand() % 900);
        stars[i].speed = 4.f + static_cast<float>(rand() % 22);
        stars[i].size = 1.f + static_cast<float>(rand() % 3);
        stars[i].phase = static_cast<float>(rand() % 628) / 100.f;
    }

    computeLayout();

    // footer button cluster (right aligned)
    const float by = footerRect.position.y + 16.f;
    const float bh = 50.f;
    float x = footerRect.position.x + footerRect.size.x - 28.f;
    const float widths[5] = {150.f, 104.f, 190.f, 128.f, 186.f};
    const int order[5] = {4, 3, 2, 1, 0};
    for (int k = 0; k < 5; k++) {
        int idx = order[k];
        x -= widths[idx];
        buttons[idx].rect = sf::FloatRect({x, by}, {widths[idx], bh});
        buttons[idx].action = idx;
        buttons[idx].enabled = true;
        buttons[idx].hover = false;
        x -= 12.f;
        if (idx == 2) x -= 18.f;
    }
    strcpy(buttons[0].label, "PAUSE");
    strcpy(buttons[1].label, "SPEED x2");
    strcpy(buttons[2].label, "QUARANTINE");
    strcpy(buttons[3].label, "UNDO");
    strcpy(buttons[4].label, "SAVE REPORT");

    return true;
}

// ------------------------------------------------------------------- input

// Translates a click into a command / selection. Time: O(1)
void Gui::handleClick() {
    // boot splash: any click skips it
    if (bootTime < 1.8f) {
        bootTime = 1.8f;
        return;
    }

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
    float bestD = 38.f * 38.f;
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

    // 4. empty click: drop the selection (the assessment stays visible)
    if (mapRect.contains(mousePos)) selectedNode = -1;
}

// Mouse events only - main.cpp owns the keyboard shortcuts. Time: O(1)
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
    if (cmdCount >= 8) return;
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

// Burst of particles at a point (alert impact effect). Time: O(count)
void Gui::spawnBurst(sf::Vector2f at, sf::Color color, int count) {
    for (int i = 0; i < count; i++) {
        if (particleCount >= 160) return;
        GuiParticle& p = particles[particleCount++];
        float ang = (static_cast<float>(rand() % 628)) / 100.f;
        float spd = 60.f + static_cast<float>(rand() % 180);
        p.x = at.x;
        p.y = at.y;
        p.vx = std::cos(ang) * spd;
        p.vy = std::sin(ang) * spd;
        p.life = 1.f;
        p.color = color;
    }
}

// Newest alert at the top of the feed + full impact treatment.
// Time: O(RECENT_ALERTS)
void Gui::pushAlert(const Alert& a) {
    for (int i = RECENT_ALERTS - 1; i > 0; i--) {
        feed[i] = feed[i - 1];
        feedAnim[i] = feedAnim[i - 1];
    }
    feed[0] = a;
    feedAnim[0] = 0.f;                    // slide-in animation
    if (feedCount < RECENT_ALERTS) feedCount++;

    sf::Color sev = severityColor(a.severity);
    if (a.targetNode >= 0 && a.targetNode < MAX_NODES) {
        nodeFlash[a.targetNode] = 1.f;
        nodeFlashColor[a.targetNode] = sev;
        spawnBurst(nodePos[a.targetNode], sev, 18);
    }
    screenFlash = (a.severity == SEV_CRITICAL) ? 0.55f : 0.25f;
    if (a.severity == SEV_CRITICAL) {
        shakeTime = 0.45f;                // criticals shake the whole console
        spawnBurst(nodePos[a.targetNode >= 0 ? a.targetNode : 0], COL_WHITE, 10);
    }
}

// Top of the priority MinHeap, shown as glowing chips. Time: O(1)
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
    if (toastCount == 3) {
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

// Per-frame animation clock. Time: O(V + particles + stars)
void Gui::update(float dt) {
    animTime += dt;
    bgPulse += dt * 2.f;
    if (bgPulse > 6.28318f) bgPulse -= 6.28318f;
    titleFloat += dt;
    if (bootTime < 1.8f) bootTime += dt;

    // stars drift downward and twinkle
    for (int i = 0; i < 90; i++) {
        stars[i].y += stars[i].speed * dt;
        if (stars[i].y > 910.f) {
            stars[i].y = -6.f;
            stars[i].x = static_cast<float>(rand() % 1600);
        }
    }

    // particle physics (velocity + slight gravity + fade)
    for (int i = 0; i < particleCount; i++) {
        particles[i].x += particles[i].vx * dt;
        particles[i].y += particles[i].vy * dt;
        particles[i].vy += 120.f * dt;
        particles[i].life -= dt * 1.35f;
    }
    for (int i = 0; i < particleCount; i++) {
        if (particles[i].life <= 0.f) {
            particles[i] = particles[particleCount - 1];
            particleCount--;
            i--;
        }
    }

    // packets travel along links
    packetTimer -= dt;
    if (packetTimer <= 0.f && packetCount < 28) {
        packetTimer = 0.35f;
        int n = graph->nodeCount();
        if (n > 1) {
            int u = rand() % n;
            int deg = graph->neighbors(u).size();
            if (deg > 0) {
                int pick = rand() % deg;
                int v = -1;
                int k = 0;
                for (const LinkedList<Edge>::Node* p = graph->neighbors(u).head();
                     p != nullptr; p = p->next, k++) {
                    if (k == pick) { v = p->data.to; break; }
                }
                if (v >= 0) {
                    GuiPacket& pk = packets[packetCount++];
                    pk.from = u;
                    pk.to = v;
                    pk.t = 0.f;
                    pk.speed = 0.22f + (static_cast<float>(rand() % 40)) / 100.f;
                }
            }
        }
    }
    for (int i = 0; i < packetCount; i++) {
        packets[i].t += packets[i].speed * dt;
        if (packets[i].t >= 1.f) {
            packets[i] = packets[packetCount - 1];
            packetCount--;
            i--;
        }
    }

    // alert flashes + feed slide-ins
    for (int i = 0; i < MAX_NODES; i++) {
        if (nodeFlash[i] > 0.f) {
            nodeFlash[i] -= dt * 1.5f;
            if (nodeFlash[i] < 0.f) nodeFlash[i] = 0.f;
        }
    }
    for (int i = 0; i < RECENT_ALERTS; i++) {
        if (feedAnim[i] < 1.f) {
            feedAnim[i] += dt * 3.2f;
            if (feedAnim[i] > 1.f) feedAnim[i] = 1.f;
        }
    }

    // flash + shake decay
    if (screenFlash > 0.f) {
        screenFlash -= dt * 2.2f;
        if (screenFlash < 0.f) screenFlash = 0.f;
    }
    if (shakeTime > 0.f) {
        shakeTime -= dt;
        if (shakeTime > 0.f) {
            shakeX = randf() * 14.f * shakeTime;
            shakeY = randf() * 10.f * shakeTime;
        } else {
            shakeX = 0.f;
            shakeY = 0.f;
        }
    }

    // toasts age out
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
        float bestD = 38.f * 38.f;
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

// Everything, under screen shake, with flash overlay on top. Time: O(V + E)
void Gui::draw(sf::RenderWindow& window) {
    // apply screen shake to the whole scene
    sf::View view = window.getView();
    sf::Vector2f center = view.getCenter();
    view.setCenter({center.x + shakeX, center.y + shakeY});
    window.setView(view);

    drawBackground(window);

    if (bootTime < 1.8f) {
        drawBoot(window);
    } else {
        drawHeader(window);
        drawMap(window);
        drawAlertPanel(window);
        drawInspector(window);
        drawFooter(window);
        drawToasts(window);
    }

    // white flash overlay (alert impacts)
    if (screenFlash > 0.f) {
        sf::RectangleShape flash({LOGICAL_W, LOGICAL_H});
        flash.setPosition({0.f, 0.f});
        flash.setFillColor(withAlpha(COL_WHITE, static_cast<unsigned>(110 * screenFlash)));
        window.draw(flash);
    }

    // restore the view
    view.setCenter(center);
    window.setView(view);
}

// Starfield + gradient + vignette. Time: O(stars)
void Gui::drawBackground(sf::RenderWindow& window) {
    drawGradient(window, {0.f, 0.f}, {LOGICAL_W, LOGICAL_H}, COL_BG_TOP, COL_BG_BOT);

    // twinkling stars
    for (int i = 0; i < 90; i++) {
        float tw = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(animTime * 1.6f + stars[i].phase));
        sf::CircleShape star(stars[i].size * 0.5f, 8);
        star.setOrigin({stars[i].size * 0.5f, stars[i].size * 0.5f});
        star.setPosition({stars[i].x, stars[i].y});
        star.setFillColor(withAlpha(COL_CYAN, static_cast<unsigned>(80 + 150 * tw)));
        window.draw(star);
    }

    // vignette (four soft gradient strips at the edges)
    drawGradient(window, {0.f, 0.f}, {LOGICAL_W, 120.f}, COL_BG_BOT, withAlpha(COL_BG_BOT, 0));
    drawGradient(window, {0.f, LOGICAL_H - 160.f}, {LOGICAL_W, 160.f}, withAlpha(COL_BG_BOT, 0), COL_BG_BOT);
}

// Boot splash: title scales in over the starfield. Time: O(1)
void Gui::drawBoot(sf::RenderWindow& window) {
    float p = bootTime / 1.8f;
    float scale = 0.4f + 0.6f * easeOut(p * 2.2f > 1.f ? 1.f : p * 2.2f);

    char title[16];
    strcpy(title, "CYBERGUARD");
    sf::Vector2f center = {LOGICAL_W * 0.5f, LOGICAL_H * 0.42f};

    // glowing underline that grows with the boot bar
    drawGradient(window, {LOGICAL_W * 0.5f - 300.f * easeOut(p), LOGICAL_H * 0.58f},
                 {600.f * easeOut(p), 3.f}, COL_CYAN, COL_TEAL);

    sf::Text txt(fontBold, title, static_cast<unsigned>(88 * scale));
    sf::FloatRect b = txt.getLocalBounds();
    txt.setPosition({center.x - b.position.x - b.size.x * 0.5f,
                     center.y - b.position.y - b.size.y * 0.5f});
    float glowPulse = 5.f + 3.f * std::sin(bgPulse * 1.4f);
    txt.setFillColor(withAlpha(COL_CYAN, 200));
    txt.setOutlineColor(withAlpha(COL_CYAN, 120));
    txt.setOutlineThickness(glowPulse);
    window.draw(txt);
    txt.setFillColor(COL_WHITE);
    txt.setOutlineThickness(0.f);
    window.draw(txt);

    if (p > 0.35f) {
        float sub = (p - 0.35f) / 0.4f;
        if (sub > 1.f) sub = 1.f;
        drawTextCentered(window, fontMed, "NETWORK DEFENSE CONSOLE", 18,
                         withAlpha(COL_GOLD, static_cast<unsigned>(255 * sub)),
                         {LOGICAL_W * 0.5f, LOGICAL_H * 0.58f + 30.f}, 2.2f);
    }
    if (p > 0.55f) {
        float sub = (p - 0.55f) / 0.3f;
        if (sub > 1.f) sub = 1.f;
        drawTextCentered(window, fontReg, "T-LOADING CAPTURE...", 11,
                         withAlpha(COL_TEXT_DIM, static_cast<unsigned>(230 * sub)),
                         {LOGICAL_W * 0.5f, LOGICAL_H * 0.58f + 66.f}, 1.6f);
    }
}

// Top chrome: glowing brand, floating title, live clock, status pill. O(1)
void Gui::drawHeader(sf::RenderWindow& window) {
    drawGradient(window, {0.f, 0.f}, {LOGICAL_W, 100.f}, COL_PANEL_HI, withAlpha(COL_BG_TOP, 200));
    drawThickLine(window, {0.f, 99.f}, {LOGICAL_W, 99.f}, 2.f, withAlpha(COL_CYAN, 70));
    // moving shimmer along the header edge
    float sx = std::fmod(animTime * 220.f, LOGICAL_W + 420.f) - 210.f;
    drawGradient(window, {sx, 97.f}, {210.f, 3.f}, withAlpha(COL_CYAN, 0), withAlpha(COL_CYAN, 190));
    drawGradient(window, {sx + 210.f, 97.f}, {210.f, 3.f}, withAlpha(COL_CYAN, 190), withAlpha(COL_CYAN, 0));

    // shield mark with pulsing halo
    float halo = 4.f + 2.5f * std::sin(bgPulse * 1.2f);
    sf::ConvexShape shield(5);
    shield.setPoint(0, {0.f, 2.f});
    shield.setPoint(1, {42.f, 2.f});
    shield.setPoint(2, {42.f, 24.f});
    shield.setPoint(3, {21.f, 50.f});
    shield.setPoint(4, {0.f, 24.f});
    shield.setPosition({30.f, 22.f});
    shield.setFillColor(withAlpha(COL_CYAN, 36));
    shield.setOutlineColor(COL_CYAN);
    shield.setOutlineThickness(2.5f + halo * 0.25f);
    window.draw(shield);
    sf::CircleShape core(6.f + 1.2f * std::sin(bgPulse * 2.f), 16);
    core.setOrigin({core.getRadius(), core.getRadius()});
    core.setPosition({51.f, 47.f});
    core.setFillColor(withAlpha(COL_CYAN, 220));
    window.draw(core);

    // floating brand title (wobble like the game logo)
    float wobble = std::sin(titleFloat * 1.7f) * 4.f;
    drawGlowText(window, fontBold, "CYBERGUARD", 40, COL_WHITE, {88.f + wobble, 18.f},
                 withAlpha(COL_CYAN, 110), 7.f, 1.12f);
    drawText(window, fontMed, "NETWORK DEFENSE CONSOLE", 12, COL_GOLD, {90.f, 70.f}, 2.4f);

    // right cluster: clock, speed chip, status pill
    char clockText[16];
    formatClock(stats.simTime, clockText);
    char clockLine[24];
    sprintf(clockLine, "T+ %s", clockText);
    drawGlowText(window, fontBold, clockLine, 26, COL_CYAN, {1218.f, 28.f},
                 withAlpha(COL_CYAN, 70), 4.f);

    // speed chip
    sf::FloatRect speedRect({1372.f, 30.f}, {64.f, 34.f});
    drawGradient(window, speedRect.position, speedRect.size, withAlpha(COL_TEAL, 60), withAlpha(COL_TEAL, 30));
    char speedText[8];
    sprintf(speedText, "x%d", 1 << stats.speedIndex);
    drawTextCentered(window, fontBold, speedText, 15, COL_WHITE,
                     {speedRect.position.x + speedRect.size.x * 0.5f,
                      speedRect.position.y + speedRect.size.y * 0.5f});

    // status pill with pulsing dot
    sf::FloatRect pill({1452.f, 30.f}, {124.f, 34.f});
    sf::Color pillColor = stats.streaming ? (stats.paused ? COL_GOLD : COL_GREEN) : COL_SLATE;
    drawGradient(window, pill.position, pill.size, withAlpha(pillColor, 55), withAlpha(pillColor, 25));
    sf::CircleShape dot(5.5f + 1.5f * std::sin(bgPulse * 2.4f), 14);
    dot.setOrigin({dot.getRadius(), dot.getRadius()});
    dot.setPosition({pill.position.x + 18.f, pill.position.y + 17.f});
    dot.setFillColor(pillColor);
    window.draw(dot);
    const char* pillText = !stats.streaming ? "COMPLETE" : (stats.paused ? "PAUSED" : "STREAMING");
    drawText(window, fontBold, pillText, 12, COL_WHITE, {pill.position.x + 32.f, pill.position.y + 10.f}, 1.4f);
}

// The network map: links with travelling packets, glowing devices, bursts.
// Time: O(V + E)
void Gui::drawMap(sf::RenderWindow& window) {
    drawPanel(window, mapRect, COL_TEAL);

    drawGlowText(window, fontBold, "NETWORK TOPOLOGY", 20, COL_WHITE,
                 {mapRect.position.x + 22.f, mapRect.position.y + 14.f},
                 withAlpha(COL_TEAL, 80), 4.f, 1.15f);
    char meta[64];
    sprintf(meta, "%d DEVICES / %d LINKS", graph->nodeCount(), graph->edgeCount());
    drawTextRight(window, fontReg, meta, 12, COL_TEXT_DIM,
                  mapRect.position.x + mapRect.size.x - 22.f, mapRect.position.y + 22.f, 1.2f);

    const int n = graph->nodeCount();

    // links (drawn once per undirected edge)
    for (int u = 0; u < n; u++) {
        for (const LinkedList<Edge>::Node* p = graph->neighbors(u).head();
             p != nullptr; p = p->next) {
            int v = p->data.to;
            if (v <= u) continue;
            sf::Vector2f a = nodePos[u];
            sf::Vector2f b = nodePos[v];
            drawThickLine(window, a, b, 3.f, withAlpha(COL_EDGE, 170));

            // risk weight on the link (small gold chip)
            char wtxt[8];
            sprintf(wtxt, "%d", p->data.weight);
            sf::Vector2f mid = lerp2f(a, b, 0.5f);
            drawTextCentered(window, fontBold, wtxt, 11, COL_GOLD, {mid.x, mid.y - 14.f});
        }
    }

    // travelling packets with trails (the network feels alive)
    for (int i = 0; i < packetCount; i++) {
        if (packets[i].from >= n || packets[i].to >= n) continue;
        sf::Vector2f a = nodePos[packets[i].from];
        sf::Vector2f b = nodePos[packets[i].to];
        for (int trail = 0; trail < 3; trail++) {
            float tt = packets[i].t - trail * 0.05f;
            if (tt < 0.f) continue;
            sf::Vector2f pos = lerp2f(a, b, tt);
            sf::CircleShape dot(3.6f - trail * 1.1f, 10);
            dot.setOrigin({dot.getRadius(), dot.getRadius()});
            dot.setPosition(pos);
            dot.setFillColor(withAlpha(COL_CYAN, 220 - trail * 70));
            window.draw(dot);
        }
    }

    // blast radius halos (BFS result)
    if (hasAnalysis) {
        for (int i = 0; i < analysis.reachCount; i++) {
            int id = analysis.reach[i];
            if (id < 0 || id >= n) continue;
            float r = 40.f + 3.f * std::sin(bgPulse * 1.4f + id);
            sf::CircleShape halo(r, 26);
            halo.setOrigin({r, r});
            halo.setPosition(nodePos[id]);
            halo.setFillColor(withAlpha(COL_CYAN, 26));
            window.draw(halo);
        }
        if (analysis.source >= 0 && analysis.source < n) {
            float r = 46.f + 4.f * std::sin(bgPulse * 1.8f);
            sf::CircleShape halo(r, 26);
            halo.setOrigin({r, r});
            halo.setPosition(nodePos[analysis.source]);
            halo.setFillColor(withAlpha(analysisIncident ? COL_RED : COL_CYAN, 40));
            window.draw(halo);
        }
    }

    // cheapest path to the critical asset, glowing gold with flowing dashes
    if (hasAnalysis && analysis.pathLen > 1) {
        for (int i = 0; i + 1 < analysis.pathLen; i++) {
            int u = analysis.path[i];
            int v = analysis.path[i + 1];
            if (u < 0 || u >= n || v < 0 || v >= n) continue;
            sf::Vector2f a = nodePos[u];
            sf::Vector2f b = nodePos[v];
            drawThickLine(window, a, b, 8.f, withAlpha(COL_GOLD, 46));   // glow
            drawThickLine(window, a, b, 3.5f, withAlpha(COL_GOLD, 200));

            float len = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
            float phase = std::fmod(animTime * 90.f, 26.f);
            for (float s = -phase; s < len; s += 26.f) {
                float s0 = (s < 0.f) ? 0.f : s;
                float s1 = s + 13.f;
                if (s1 > len) s1 = len;
                if (s1 > s0)
                    drawThickLine(window, lerp2f(a, b, s0 / len), lerp2f(a, b, s1 / len),
                                  2.5f, COL_WHITE);
            }
        }
    }

    // hop badges
    if (hasAnalysis) {
        for (int i = 0; i < analysis.reachCount; i++) {
            int id = analysis.reach[i];
            if (id < 0 || id >= n) continue;
            sf::FloatRect chip({nodePos[id].x + 26.f, nodePos[id].y - 42.f}, {26.f, 19.f});
            drawGradient(window, chip.position, chip.size, withAlpha(COL_CYAN, 190), withAlpha(COL_TEAL, 150));
            char hop[8];
            sprintf(hop, "%d", analysis.hops[i]);
            drawTextCentered(window, fontBold, hop, 11, COL_INK,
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

        // breathing outer glow for devices under stress
        float speed = (status == STATUS_INFECTED) ? 3.2f : 1.8f;
        if (status == STATUS_INFECTED || status == STATUS_SUSPICIOUS) {
            float pulse = 0.5f + 0.5f * std::sin(animTime * speed + i * 0.7f);
            float r = 36.f + 7.f * pulse;
            sf::CircleShape glow(r, 26);
            glow.setOrigin({r, r});
            glow.setPosition(pos);
            glow.setFillColor(withAlpha(sColor, static_cast<unsigned>(30 + 55 * pulse)));
            window.draw(glow);
        } else {
            float r = 36.f;
            sf::CircleShape glow(r, 26);
            glow.setOrigin({r, r});
            glow.setPosition(pos);
            glow.setFillColor(withAlpha(sColor, 24));
            window.draw(glow);
        }

        // disc + thick status ring
        sf::CircleShape body(28.f, 30);
        body.setOrigin({28.f, 28.f});
        body.setPosition(pos);
        body.setFillColor(COL_BG_TOP);
        body.setOutlineColor(status == STATUS_QUARANTINED ? withAlpha(sColor, 150) : sColor);
        body.setOutlineThickness(4.f);
        window.draw(body);

        // quarantined: hatch it out
        if (status == STATUS_QUARANTINED) {
            drawThickLine(window, {pos.x - 15.f, pos.y - 15.f}, {pos.x + 15.f, pos.y + 15.f}, 3.f, withAlpha(COL_SLATE, 220));
            drawThickLine(window, {pos.x + 15.f, pos.y - 15.f}, {pos.x - 15.f, pos.y + 15.f}, 3.f, withAlpha(COL_SLATE, 220));
        }

        // critical asset marker (pulsing gold diamond above)
        if (dev.critical) {
            float bob = 3.f * std::sin(animTime * 2.4f + i);
            sf::ConvexShape diamond(4);
            diamond.setPoint(0, {0.f, -9.f});
            diamond.setPoint(1, {9.f, 0.f});
            diamond.setPoint(2, {0.f, 9.f});
            diamond.setPoint(3, {-9.f, 0.f});
            diamond.setPosition({pos.x, pos.y - 48.f + bob});
            diamond.setFillColor(COL_GOLD);
            diamond.setOutlineColor(withAlpha(COL_GOLD, 90));
            diamond.setOutlineThickness(4.f);
            window.draw(diamond);
        }

        // alert flash: expanding ring in the severity colour
        if (nodeFlash[i] > 0.f) {
            float f = nodeFlash[i];
            float r = 28.f + 60.f * (1.f - f);
            sf::CircleShape flash(r, 26);
            flash.setOrigin({r, r});
            flash.setPosition(pos);
            flash.setFillColor(sf::Color::Transparent);
            flash.setOutlineColor(withAlpha(nodeFlashColor[i], static_cast<unsigned>(200 * f)));
            flash.setOutlineThickness(3.f);
            window.draw(flash);
        }

        // hover / selection
        if (hoveredNode == i && selectedNode != i) {
            sf::CircleShape hover(34.f, 26);
            hover.setOrigin({34.f, 34.f});
            hover.setPosition(pos);
            hover.setFillColor(sf::Color::Transparent);
            hover.setOutlineColor(withAlpha(COL_WHITE, 150));
            hover.setOutlineThickness(2.f);
            window.draw(hover);
        }
        if (selectedNode == i) {
            const float c = 42.f;
            const float o = 38.f;
            sf::Color bc = COL_CYAN;
            float glow = 6.f;
            drawThickLine(window, {pos.x - o, pos.y - o + c}, {pos.x - o, pos.y - o}, glow, withAlpha(bc, 70));
            drawThickLine(window, {pos.x - o, pos.y - o}, {pos.x - o + c, pos.y - o}, glow, withAlpha(bc, 70));
            drawThickLine(window, {pos.x + o - c, pos.y - o}, {pos.x + o, pos.y - o}, glow, withAlpha(bc, 70));
            drawThickLine(window, {pos.x + o, pos.y - o}, {pos.x + o, pos.y - o + c}, glow, withAlpha(bc, 70));
            drawThickLine(window, {pos.x - o, pos.y + o - c}, {pos.x - o, pos.y + o}, glow, withAlpha(bc, 70));
            drawThickLine(window, {pos.x - o, pos.y + o}, {pos.x - o + c, pos.y + o}, glow, withAlpha(bc, 70));
            drawThickLine(window, {pos.x + o - c, pos.y + o}, {pos.x + o, pos.y + o}, glow, withAlpha(bc, 70));
            drawThickLine(window, {pos.x + o, pos.y + o - c}, {pos.x + o, pos.y + o}, glow, withAlpha(bc, 70));
        }

        // id in the disc, name + ip under it
        char idText[8];
        sprintf(idText, "%d", i);
        drawGlowCentered(window, fontBold, idText, 18, sColor, {pos.x, pos.y - 1.f},
                         withAlpha(sColor, 70), 3.f);
        sf::Color nameColor = (status == STATUS_QUARANTINED) ? COL_TEXT_DIM : COL_WHITE;
        drawGlowCentered(window, fontBold, dev.name, 13, nameColor, {pos.x, pos.y + 40.f},
                         withAlpha(COL_BG_BOT, 200), 3.f);
        char ipText[16];
        ipToString(dev.ip, ipText);
        drawTextCentered(window, fontReg, ipText, 11, COL_TEXT_DIM, {pos.x, pos.y + 57.f});
    }

    // legend
    {
        float lx = mapRect.position.x + 22.f;
        float ly = mapRect.position.y + mapRect.size.y - 30.f;
        struct LegendItem { sf::Color color; const char* text; bool diamond; };
        const LegendItem items[6] = {
            {COL_GREEN, "SAFE",        false},
            {COL_GOLD,  "SUSPICIOUS",  false},
            {COL_RED,   "INFECTED",    false},
            {COL_SLATE, "QUARANTINED", false},
            {COL_GOLD,  "CRITICAL ASSET", true},
            {COL_EDGE,  "LINK (RISK)", false},
        };
        for (int i = 0; i < 6; i++) {
            float x = lx + i * 158.f;
            if (items[i].diamond) {
                sf::ConvexShape d(4);
                d.setPoint(0, {0.f, -6.f});
                d.setPoint(1, {6.f, 0.f});
                d.setPoint(2, {0.f, 6.f});
                d.setPoint(3, {-6.f, 0.f});
                d.setPosition({x + 6.f, ly + 7.f});
                d.setFillColor(items[i].color);
                window.draw(d);
            } else {
                sf::CircleShape dot(6.f, 12);
                dot.setOrigin({6.f, 6.f});
                dot.setPosition({x + 6.f, ly + 7.f});
                dot.setFillColor(items[i].color);
                window.draw(dot);
            }
            drawText(window, fontMed, items[i].text, 10, COL_TEXT_DIM, {x + 20.f, ly}, 1.2f);
        }
    }
}

// Alert feed: glowing priority chips + animated rows. Time: O(RECENT_ALERTS)
void Gui::drawAlertPanel(sf::RenderWindow& window) {
    drawPanel(window, alertRect, COL_RED);

    drawGlowText(window, fontBold, "ALERT FEED", 20, COL_WHITE,
                 {alertRect.position.x + 22.f, alertRect.position.y + 14.f},
                 withAlpha(COL_RED, 80), 4.f, 1.15f);
    char count[24];
    sprintf(count, "%d RAISED", stats.alertCount);
    // count badge glows red while under attack
    sf::FloatRect badge({alertRect.position.x + alertRect.size.x - 118.f, alertRect.position.y + 14.f}, {96.f, 26.f});
    sf::Color badgeCol = stats.alertCount > 0 ? COL_RED : COL_EDGE;
    float badgePulse = stats.alertCount > 0 ? (0.5f + 0.5f * std::sin(bgPulse * 2.2f)) : 0.f;
    drawGradient(window, badge.position, badge.size,
                 withAlpha(badgeCol, static_cast<unsigned>(70 + 50 * badgePulse)),
                 withAlpha(badgeCol, 35));
    drawTextCentered(window, fontBold, count, 11, COL_WHITE,
                     {badge.position.x + badge.size.x * 0.5f,
                      badge.position.y + badge.size.y * 0.5f}, 1.1f);

    // threat queue chips (priority MinHeap top)
    drawText(window, fontMed, "THREAT QUEUE", 10, COL_GOLD,
             {alertRect.position.x + 22.f, alertRect.position.y + 52.f}, 1.6f);
    for (int i = 0; i < priorityCount; i++) {
        float x = alertRect.position.x + 22.f + i * 168.f;
        sf::FloatRect chip({x, alertRect.position.y + 68.f}, {158.f, 28.f});
        sf::Color sc = severityColor(priorityTop[i].severity);
        float glow = 0.5f + 0.5f * std::sin(bgPulse * 2.6f + i * 1.1f);
        drawGradient(window, chip.position, chip.size,
                     withAlpha(sc, static_cast<unsigned>(60 + 50 * glow)), withAlpha(sc, 28));
        sf::CircleShape dot(4.5f, 12);
        dot.setOrigin({4.5f, 4.5f});
        dot.setPosition({chip.position.x + 13.f, chip.position.y + 14.f});
        dot.setFillColor(COL_WHITE);
        window.draw(dot);
        char ipText[16];
        ipToString(priorityTop[i].srcIP, ipText);
        drawText(window, fontBold, ipText, 11, COL_WHITE, {chip.position.x + 24.f, chip.position.y + 8.f});
    }

    // feed rows (newest first, slide-in)
    for (int i = 0; i < feedCount; i++) {
        float slide = (1.f - easeOut(feedAnim[i])) * 60.f;
        float y = alertRect.position.y + 108.f + i * 36.f;
        sf::FloatRect row({alertRect.position.x + 18.f + slide, y}, {alertRect.size.x - 36.f, 32.f});
        feedRow[i] = row;

        bool hot = row.contains(mousePos);
        sf::Color bg = hot ? withAlpha(COL_WHITE, 22) : withAlpha(COL_WHITE, 10);
        drawGradient(window, row.position, row.size, withAlpha(bg, 26), withAlpha(bg, 14));

        sf::Color sc = severityColor(feed[i].severity);
        drawThickLine(window, {row.position.x + 1.5f, row.position.y + 3.f},
                             {row.position.x + 1.5f, row.position.y + row.size.y - 3.f}, 4.f, sc);

        // severity badge: bright fill, dark text (game-menu style)
        sf::FloatRect sevChip({row.position.x + 12.f, row.position.y + 6.f}, {74.f, 20.f});
        drawGradient(window, sevChip.position, sevChip.size, sc, withAlpha(sc, 180));
        drawTextCentered(window, fontBold, severityShort(feed[i].severity), 9, COL_INK,
                         {sevChip.position.x + sevChip.size.x * 0.5f,
                          sevChip.position.y + sevChip.size.y * 0.5f}, 1.1f);

        drawText(window, fontBold, alertTypeName(feed[i].type), 11, COL_WHITE,
                 {row.position.x + 96.f, row.position.y + 10.f}, 1.1f);

        char ipText[16];
        ipToString(feed[i].srcIP, ipText);
        drawText(window, fontReg, ipText, 12, withAlpha(COL_CYAN, 235), {row.position.x + 186.f, row.position.y + 9.f});

        char target[40];
        if (feed[i].targetNode >= 0 && feed[i].targetNode < graph->nodeCount())
            sprintf(target, "> %s", graph->node(feed[i].targetNode).name);
        else
            sprintf(target, "> unknown");
        drawText(window, fontReg, target, 11, COL_TEXT_DIM, {row.position.x + 306.f, row.position.y + 10.f});

        char tText[16];
        sprintf(tText, "t=%d", feed[i].time);
        drawTextRight(window, fontReg, tText, 10, COL_TEXT_DIM,
                      row.position.x + row.size.x - 12.f, row.position.y + 10.f);
    }

    if (feedCount == 0) {
        float blink = 0.4f + 0.6f * (0.5f + 0.5f * std::sin(bgPulse * 1.6f));
        drawText(window, fontMed, "SCANNING CAPTURE FOR ALERTS...", 13,
                 withAlpha(COL_CYAN, static_cast<unsigned>(220 * blink)),
                 {alertRect.position.x + 22.f, alertRect.position.y + 130.f}, 1.4f);
    }
}

// Inspector: selected device + live impact assessment. Time: O(V)
void Gui::drawInspector(sf::RenderWindow& window) {
    drawPanel(window, inspectRect, COL_CYAN);

    drawGlowText(window, fontBold, "INSPECTOR", 20, COL_WHITE,
                 {inspectRect.position.x + 22.f, inspectRect.position.y + 14.f},
                 withAlpha(COL_CYAN, 80), 4.f, 1.15f);

    float x = inspectRect.position.x + 22.f;
    float y = inspectRect.position.y + 52.f;

    if (selectedNode >= 0 && selectedNode < graph->nodeCount()) {
        const DeviceInfo& dev = graph->node(selectedNode);
        sf::Color sc = statusColor(dev.status);

        drawGlowText(window, fontBold, dev.name, 26, COL_WHITE, {x, y},
                     withAlpha(sc, 90), 5.f);

        // status badge (bright fill, dark text)
        sf::Color bcol = sc;
        sf::FloatRect pill({inspectRect.position.x + inspectRect.size.x - 158.f, y + 2.f}, {136.f, 28.f});
        drawGradient(window, pill.position, pill.size, bcol, withAlpha(bcol, 190));
        drawTextCentered(window, fontBold, statusName(dev.status), 11, COL_INK,
                         {pill.position.x + pill.size.x * 0.5f,
                          pill.position.y + pill.size.y * 0.5f}, 1.15f);

        char line[128];
        char ipText[16];
        ipToString(dev.ip, ipText);
        sprintf(line, "ID %d   IP %s   LINKS %d   %s",
                selectedNode, ipText, graph->neighbors(selectedNode).size(),
                dev.critical ? "CRITICAL ASSET" : "STANDARD DEVICE");
        drawText(window, fontMed, line, 12,
                 dev.critical ? COL_GOLD : COL_TEXT_DIM, {x, y + 38.f});

        if (hasAnalysis && analysis.source == selectedNode) {
            char impact[128];
            sprintf(impact, "%s - BLAST RADIUS %d NODES",
                    analysisIncident ? "ACTIVE INCIDENT" : "IMPACT ASSESSMENT",
                    analysis.reachCount);
            drawGlowText(window, fontBold, impact, 13,
                         analysisIncident ? COL_RED : COL_CYAN, {x, y + 66.f},
                         withAlpha(analysisIncident ? COL_RED : COL_CYAN, 70), 3.f, 1.1f);

            char path[140];
            if (analysis.criticalNode >= 0) {
                sprintf(path, "PATH TO %s - %d HOPS - RISK COST %d - AT RISK: %s",
                        graph->node(analysis.criticalNode).name,
                        analysis.pathLen - 1, analysis.pathCost,
                        analysis.criticalReachable ? "YES" : "CONTAINED");
                drawText(window, fontReg, path, 11, COL_GOLD, {x, y + 92.f});
            } else {
                sprintf(path, "NO CRITICAL ASSET REACHABLE - CONTAINED");
                drawText(window, fontBold, path, 12, COL_GREEN, {x, y + 92.f});
            }
        } else {
            drawText(window, fontReg, "QUARANTINE ISOLATES THIS DEVICE FROM THE GRAPH.",
                     11, COL_TEXT_DIM, {x, y + 66.f});
        }
    } else {
        drawText(window, fontBold, "NO DEVICE SELECTED", 18, COL_TEXT_DIM, {x, y + 2.f});

        int safe = 0, susp = 0, inf = 0, quar = 0, crit = 0;
        for (int i = 0; i < graph->nodeCount(); i++) {
            switch (graph->getStatus(i)) {
                case STATUS_SAFE: safe++; break;
                case STATUS_SUSPICIOUS: susp++; break;
                case STATUS_INFECTED: inf++; break;
                case STATUS_QUARANTINED: quar++; break;
            }
            if (graph->node(i).critical) crit++;
        }

        // big status numbers (scoreboard style)
        struct StatCell { int v; sf::Color c; const char* cap; };
        const StatCell cells[4] = {
            {safe,  COL_GREEN, "SAFE"},
            {susp,  COL_GOLD,  "SUSP"},
            {inf,   COL_RED,   "INF"},
            {quar,  COL_SLATE, "QUAR"},
        };
        float cx = x;
        for (int i = 0; i < 4; i++) {
            char num[8];
            sprintf(num, "%d", cells[i].v);
            drawGlowText(window, fontBold, num, 30, cells[i].c, {cx, y + 42.f},
                         withAlpha(cells[i].c, 60), 4.f);
            drawText(window, fontMed, cells[i].cap, 10, COL_TEXT_DIM, {cx + 2.f, y + 82.f}, 1.4f);
            cx += 118.f;
        }

        char line[128];
        sprintf(line, "%d DEVICES  %d LINKS  %d CRITICAL  BLACKLIST %d",
                graph->nodeCount(), graph->edgeCount(), crit, stats.blacklistCount);
        drawText(window, fontReg, line, 11, COL_TEXT_DIM, {x, y + 112.f});
    }
}

// Footer: glowing buttons, progress bar, hints. Time: O(1)
void Gui::drawFooter(sf::RenderWindow& window) {
    drawPanel(window, footerRect, COL_EDGE);

    // status line
    char clockText[16];
    formatClock(stats.simTime, clockText);
    const char* mode = !stats.streaming ? "CAPTURE COMPLETE" : (stats.paused ? "PAUSED" : "STREAMING");
    char status[128];
    sprintf(status, "%s   T+ %s   ENTRIES %d/%d   ALERTS %d",
            mode, clockText, stats.logsDone, stats.logsTotal, stats.alertCount);
    drawGlowText(window, fontBold, status, 14, COL_WHITE,
                 {footerRect.position.x + 28.f, footerRect.position.y + 16.f},
                 withAlpha(COL_CYAN, 50), 3.f, 1.1f);

    // progress bar (glowing fill)
    sf::FloatRect bar({footerRect.position.x + 28.f, footerRect.position.y + 52.f}, {560.f, 10.f});
    drawGradient(window, bar.position, bar.size, withAlpha(COL_WHITE, 16), withAlpha(COL_WHITE, 8));
    float frac = (stats.logsTotal > 0) ? static_cast<float>(stats.logsDone) / stats.logsTotal : 0.f;
    if (frac > 1.f) frac = 1.f;
    if (frac > 0.f) {
        drawGradient(window, bar.position, {bar.size.x * frac, bar.size.y}, COL_CYAN, COL_TEAL);
        // shimmer along the fill
        float sx = bar.position.x + std::fmod(animTime * 120.f, bar.size.x);
        drawGradient(window, {sx, bar.position.y}, {36.f, bar.size.y},
                     withAlpha(COL_WHITE, 0), withAlpha(COL_WHITE, 130));
        drawGradient(window, {sx + 36.f, bar.position.y}, {20.f, bar.size.y},
                     withAlpha(COL_WHITE, 130), withAlpha(COL_WHITE, 0));
    }

    // buttons: dark navy, light up white on hover (game-menu style)
    for (int i = 0; i < 5; i++) {
        const GuiButton& b = buttons[i];
        sf::Color top, bottom, labelColor, edgeColor;
        if (!b.enabled) {
            top = withAlpha(COL_WHITE, 10);
            bottom = withAlpha(COL_WHITE, 5);
            labelColor = withAlpha(COL_TEXT_DIM, 130);
            edgeColor = withAlpha(COL_EDGE, 90);
        } else if (b.hover) {
            top = COL_WHITE;
            bottom = sf::Color(190, 205, 235);
            labelColor = COL_INK;
            edgeColor = COL_WHITE;
        } else {
            top = withAlpha(COL_CYAN, 34);
            bottom = withAlpha(COL_TEAL, 22);
            labelColor = COL_WHITE;
            edgeColor = withAlpha(COL_CYAN, 130);
        }
        drawGradient(window, b.rect.position, b.rect.size, top, bottom);
        sf::RectangleShape edge(b.rect.size);
        edge.setPosition(b.rect.position);
        edge.setFillColor(sf::Color::Transparent);
        edge.setOutlineColor(edgeColor);
        edge.setOutlineThickness(1.5f);
        window.draw(edge);
        drawTextCentered(window, fontBold, b.label, 13, labelColor,
                         {b.rect.position.x + b.rect.size.x * 0.5f,
                          b.rect.position.y + b.rect.size.y * 0.5f}, 1.2f);
    }

    // hints
    drawText(window, fontReg,
             "SPACE pause   1-4 speed   Q quarantine   U undo   R save report   ESC quit",
             10, withAlpha(COL_TEXT_DIM, 200),
             {footerRect.position.x + 28.f, footerRect.position.y + 78.f}, 1.1f);
    drawTextRight(window, fontReg, "report -> data/report.txt", 10,
                  withAlpha(COL_TEXT_DIM, 200),
                  footerRect.position.x + footerRect.size.x - 28.f,
                  footerRect.position.y + 78.f, 1.1f);
}

// Banner toasts: scale-in then fade (like the game's level-up banner). O(1)
void Gui::drawToasts(sf::RenderWindow& window) {
    for (int i = 0; i < toastCount; i++) {
        const GuiToast& t = toasts[i];
        float alpha = 1.f;
        if (t.age > 3.0f) alpha = (3.6f - t.age) / 0.6f;
        if (alpha < 0.f) alpha = 0.f;

        float scale = 0.7f + 0.3f * easeOut(t.age * 4.f);
        if (t.age > 3.0f) scale = 1.f;                     // no shrink on fade-out

        float w = (30.f + std::strlen(t.text) * 8.0f) * scale;
        float h = 44.f * scale;
        float y = mapRect.position.y + mapRect.size.y - 86.f - i * 58.f;
        float cx = mapRect.position.x + 22.f + w * 0.5f;
        sf::FloatRect box({cx - w * 0.5f, y}, {w, h});

        drawGradient(window, box.position, box.size,
                     withAlpha(COL_PANEL_HI, static_cast<unsigned>(235 * alpha)),
                     withAlpha(COL_PANEL, static_cast<unsigned>(235 * alpha)));
        sf::RectangleShape edge(box.size);
        edge.setPosition(box.position);
        edge.setFillColor(sf::Color::Transparent);
        edge.setOutlineColor(withAlpha(COL_CYAN, static_cast<unsigned>(200 * alpha)));
        edge.setOutlineThickness(2.f);
        window.draw(edge);
        drawThickLine(window, {box.position.x + 3.f, box.position.y + 6.f},
                             {box.position.x + 3.f, box.position.y + box.size.y - 6.f},
                      4.f, withAlpha(COL_CYAN, static_cast<unsigned>(230 * alpha)));
        drawText(window, fontBold, t.text, static_cast<unsigned>(12 * scale),
                 withAlpha(COL_WHITE, static_cast<unsigned>(235 * alpha)),
                 {box.position.x + 16.f, box.position.y + box.size.y * 0.5f - 8.f * scale});
    }
}

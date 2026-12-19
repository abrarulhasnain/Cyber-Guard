// gui.cpp - CyberGuard console GUI (SFML 3.0). Owner: M4
//
// "Console" visual language (v2, approved design):
//   * neutral charcoal canvas, hairline panels, film grain, vignette
//   * one electric-blue accent (selection / flow / blast) + amber (Dijkstra)
//   * Space Grotesk display type over JetBrains Mono data type
//   * real button anatomy (fill / border / hover / press / kbd chips)
//   * motion everywhere but restrained: boot sequence, flowing link dots,
//     animated dashes, breathing blast rings, slide-in alerts, number rolls,
//     shimmer bars, toasts, ripples, micro-shake on critical alerts.
// The GUI only READS the Graph - engine state never changes from here.
#include "gui/gui.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// ---------------------------------------------------------------- palette
namespace {

const sf::Color COL_BG      ( 10,  10,  12);   // canvas
const sf::Color COL_PANEL   ( 16,  16,  20);   // panel fill
const sf::Color COL_PANEL2  ( 23,  23,  28);   // raised fill (tiles, chips)
const sf::Color COL_LINE    ( 38,  38,  45);   // hairline
const sf::Color COL_LINE2   ( 55,  55,  64);   // stronger hairline
const sf::Color COL_TXT     (237, 237, 240);   // primary text
const sf::Color COL_DIM     (156, 156, 166);   // secondary text
const sf::Color COL_FAINT   (102, 102, 112);   // tertiary text
const sf::Color COL_ACC     (108, 141, 255);   // accent (selection / flow)
const sf::Color COL_PATH    (245, 187,  77);   // Dijkstra / critical asset
const sf::Color COL_SAFE    ( 84, 209, 139);
const sf::Color COL_SUSP    (240, 182,  72);
const sf::Color COL_INF     (255, 102, 102);
const sf::Color COL_QUAR    (150, 150, 160);
const sf::Color COL_INK     ( 10,  10,  12);   // dark text on light fill

const float LOGICAL_W = 1600.f;
const float LOGICAL_H = 900.f;
const float BOOT_LEN  = 2.6f;                  // boot splash visible time

// ------------------------------------------------------------- color utils
sf::Color withA(sf::Color c, unsigned a) {
    c.a = static_cast<std::uint8_t>(a > 255u ? 255u : a);
    return c;
}

sf::Color mix(sf::Color a, sf::Color b, float t) {
    if (t < 0.f) t = 0.f;
    if (t > 1.f) t = 1.f;
    return sf::Color(
        static_cast<std::uint8_t>(a.r + (b.r - a.r) * t),
        static_cast<std::uint8_t>(a.g + (b.g - a.g) * t),
        static_cast<std::uint8_t>(a.b + (b.b - a.b) * t),
        static_cast<std::uint8_t>(a.a + (b.a - a.a) * t));
}

// -------------------------------------------------------------- easing etc
float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float lerpf(float a, float b, float t)    { return a + (b - a) * t; }
float easeOutCubic(float t)               { t = clampf(t, 0.f, 1.f); float u = 1.f - t; return 1.f - u * u * u; }
float easeOutBack(float t) {
    t = clampf(t, 0.f, 1.f);
    float c1 = 1.70158f, c3 = c1 + 1.f, u = t - 1.f;
    return 1.f + c3 * u * u * u + c1 * u * u;
}
float smooth01(float t)                   { t = clampf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }

sf::Color statusColor(int status) {
    switch (status) {
        case STATUS_SAFE:        return COL_SAFE;
        case STATUS_SUSPICIOUS:  return COL_SUSP;
        case STATUS_INFECTED:    return COL_INF;
        case STATUS_QUARANTINED: return COL_QUAR;
        default:                 return COL_TXT;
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

const char* sevName(int sev) {
    switch (sev) {
        case SEV_CRITICAL: return "CRITICAL";
        case SEV_HIGH:     return "HIGH";
        case SEV_MEDIUM:   return "MEDIUM";
        default:           return "UNKNOWN";
    }
}

sf::Color sevColor(int sev) {
    switch (sev) {
        case SEV_CRITICAL: return COL_INF;
        case SEV_HIGH:     return COL_SUSP;
        case SEV_MEDIUM:   return sf::Color(216, 178,  92);
        default:           return COL_DIM;
    }
}

void mmss(int seconds, char* out, int cap) {
    int m = seconds / 60, s = seconds % 60;
    snprintf(out, cap, "%02d:%02d", m, s);
}

// -------------------------------------------------------------- draw utils

// Text with horizontal alignment ('l' | 'c' | 'r'), optional tracking.
void textAt(sf::RenderWindow& w, const sf::Font& f, float size, const sf::String& s,
            sf::Color c, float x, float y, char align, float tracking = 1.f) {
    sf::Text t(f, s, static_cast<unsigned>(size));
    t.setFillColor(c);
    if (tracking != 1.f) t.setLetterSpacing(tracking);
    sf::FloatRect b = t.getLocalBounds();
    if (align == 'c')      t.setPosition({x - b.size.x * 0.5f - b.position.x, y});
    else if (align == 'r') t.setPosition({x - b.size.x - b.position.x, y});
    else                   t.setPosition({x - b.position.x, y});
    w.draw(t);
}

// Text vertically centered on y (for chips / rows), alignment as above.
void textMid(sf::RenderWindow& w, const sf::Font& f, float size, const sf::String& s,
             sf::Color c, float x, float y, char align, float tracking = 1.f) {
    sf::Text t(f, s, static_cast<unsigned>(size));
    t.setFillColor(c);
    if (tracking != 1.f) t.setLetterSpacing(tracking);
    sf::FloatRect b = t.getLocalBounds();
    float left = (align == 'c') ? x - b.size.x * 0.5f - b.position.x
               : (align == 'r') ? x - b.size.x - b.position.x
                                : x - b.position.x;
    t.setPosition({left, y - (b.size.y * 0.5f + b.position.y)});
    w.draw(t);
}

float textW(const sf::Font& f, float size, const sf::String& s, float tracking = 1.f) {
    sf::Text t(f, s, static_cast<unsigned>(size));
    if (tracking != 1.f) t.setLetterSpacing(tracking);
    return t.getLocalBounds().size.x;
}

// Rounded rectangle as a 12-point convex shape (3 points per corner).
void rrect(sf::RenderWindow& w, sf::FloatRect r, float radius,
           sf::Color fill, sf::Color outline = sf::Color::Transparent, float outlineW = 0.f) {
    float x = r.position.x, y = r.position.y, rw = r.size.x, rh = r.size.y;
    if (radius > rw * 0.5f) radius = rw * 0.5f;
    if (radius > rh * 0.5f) radius = rh * 0.5f;
    sf::ConvexShape s;
    s.setPointCount(12);
    const float k = 0.4477f;                       // circular-arc control factor
    // top edge: (x+r, y) -> (x+rw-r, y)
    s.setPoint(0,  {x + rw - radius,      y});
    s.setPoint(1,  {x + rw - radius + radius * k, y});
    s.setPoint(2,  {x + rw,              y + radius - radius * k});
    s.setPoint(3,  {x + rw,              y + rh - radius});
    s.setPoint(4,  {x + rw,              y + rh - radius + radius * k});
    s.setPoint(5,  {x + rw - radius + radius * k, y + rh});
    s.setPoint(6,  {x + radius,          y + rh});
    s.setPoint(7,  {x + radius - radius * k, y + rh});
    s.setPoint(8,  {x,                   y + rh - radius + radius * k});
    s.setPoint(9,  {x,                   y + radius});
    s.setPoint(10, {x,                   y + radius - radius * k});
    s.setPoint(11, {x + radius - radius * k, y});
    s.setFillColor(fill);
    if (outlineW > 0.f) {
        s.setOutlineColor(outline);
        s.setOutlineThickness(outlineW);
    }
    w.draw(s);
}

// Thick line between two points (quad), works for any direction.
void thickLine(sf::RenderWindow& w, sf::Vector2f a, sf::Vector2f b,
               float thickness, sf::Color c) {
    sf::Vector2f d = b - a;
    float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 0.5f) return;
    sf::Vector2f n(-d.y / len * thickness * 0.5f, d.x / len * thickness * 0.5f);
    sf::ConvexShape s;
    s.setPointCount(4);
    s.setPoint(0, {a.x + n.x, a.y + n.y});
    s.setPoint(1, {b.x + n.x, b.y + n.y});
    s.setPoint(2, {b.x - n.x, b.y - n.y});
    s.setPoint(3, {a.x - n.x, a.y - n.y});
    s.setFillColor(c);
    w.draw(s);
}

void dashedLine(sf::RenderWindow& w, sf::Vector2f a, sf::Vector2f b,
                float thickness, sf::Color c, float dash, float gap, float offset) {
    sf::Vector2f d = b - a;
    float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 1.f) return;
    sf::Vector2f u(d.x / len, d.y / len);
    float pos = -offset;
    while (pos < len) {
        float s0 = pos < 0.f ? 0.f : pos;
        float s1 = pos + dash;
        if (s1 > len) s1 = len;
        if (s1 > s0)
            thickLine(w, {a.x + u.x * s0, a.y + u.y * s0},
                      {a.x + u.x * s1, a.y + u.y * s1}, thickness, c);
        pos += dash + gap;
    }
}

void dashedCircle(sf::RenderWindow& w, sf::Vector2f c, float radius,
                  sf::Color col, float thickness, float arcFrac, float rot) {
    const int SEG = 26;
    for (int i = 0; i < SEG; i++) {
        if ((i % 2) == 1) continue;                 // every other arc = dashes
        float a0 = rot + (static_cast<float>(i) / SEG) * 6.2831853f;
        float a1 = a0 + (6.2831853f / SEG) * arcFrac;
        sf::Vector2f p0(c.x + std::cos(a0) * radius, c.y + std::sin(a0) * radius);
        sf::Vector2f p1(c.x + std::cos(a1) * radius, c.y + std::sin(a1) * radius);
        thickLine(w, p0, p1, thickness, col);
    }
}

// Small pill chip with centered text. Returns its width.
float chip(sf::RenderWindow& w, const sf::Font& f, float x, float y,
           const sf::String& label, sf::Color fg, sf::Color bg, sf::Color border,
           float size = 8.5f, float pad = 8.f, bool fromLeft = true) {
    float tw = textW(f, size, label, 1.06f);
    float cw = tw + pad * 2.f, ch = size + 9.f;
    float cx = fromLeft ? x : x - cw;
    rrect(w, sf::FloatRect({cx, y}, {cw, ch}), ch * 0.5f, bg, border, 1.f);
    textMid(w, f, size, label, fg, cx + cw * 0.5f, y + ch * 0.5f, 'c', 1.06f);
    return cw;
}

// Chevron ('>') at p pointing along unit direction u.
void chevron(sf::RenderWindow& w, sf::Vector2f p, sf::Vector2f u, float size, sf::Color c) {
    sf::Vector2f n(-u.y, u.x);
    sf::Vector2f a(p.x - u.x * size * 0.5f, p.y - u.y * size * 0.5f);
    sf::Vector2f b(p.x + u.x * size * 0.5f, p.y + u.y * size * 0.5f);
    thickLine(w, a, {b.x + n.x * size * 0.55f, b.y + n.y * size * 0.55f}, 2.f, c);
    thickLine(w, a, {b.x - n.x * size * 0.55f, b.y - n.y * size * 0.55f}, 2.f, c);
}

// Panel body used by map / feed / inspector.
void panel(sf::RenderWindow& w, sf::FloatRect r) {
    rrect(w, r, 14.f, COL_PANEL, COL_LINE, 1.f);
    // faint top-edge highlight (light from above)
    thickLine(w, {r.position.x + 14.f, r.position.y + 0.5f},
              {r.position.x + r.size.x - 14.f, r.position.y + 0.5f}, 1.f, withA(COL_LINE2, 140));
}

// Leader-dotted metric row: LABEL  .........  value
void leaderRow(sf::RenderWindow& w, const sf::Font& f, float x, float right, float y,
               const char* label, const char* tag, const char* value, sf::Color valCol) {
    textAt(w, f, 9, label, COL_FAINT, x, y, 'l', 1.2f);
    float lx = x + textW(f, 9, label, 1.2f) + 8.f;
    if (tag && tag[0]) {
        textAt(w, f, 9, tag, COL_DIM, lx, y, 'l', 1.2f);
        lx += textW(f, 9, tag, 1.2f) + 8.f;
    }
    float vw = textW(f, 10, value, 1.05f);
    float dotsEnd = right - vw - 12.f;
    for (float dx = lx + 2.f; dx < dotsEnd; dx += 7.f)
        rrect(w, sf::FloatRect({dx, y + 7.f}, {1.6f, 1.6f}), 0.8f, withA(COL_LINE2, 220));
    textAt(w, f, 10, value, valCol, right, y, 'r', 1.05f);
}

// Simple line-art glyphs for the device tiles.
enum GlyphKind { GL_GLOBE, GL_SHIELD, GL_ROUTER, GL_SERVER, GL_MONITOR };

GlyphKind glyphFor(const char* name) {
    if (std::strstr(name, "Internet")) return GL_GLOBE;
    if (std::strstr(name, "Firewall")) return GL_SHIELD;
    if (std::strstr(name, "Router"))   return GL_ROUTER;
    if (std::strstr(name, "Server"))   return GL_SERVER;
    return GL_MONITOR;
}

void drawGlyph(sf::RenderWindow& w, sf::Vector2f c, GlyphKind kind, sf::Color col) {
    switch (kind) {
        case GL_GLOBE: {
            sf::CircleShape ring(8.5f);
            ring.setPosition({c.x - 8.5f, c.y - 8.5f});
            ring.setFillColor(sf::Color::Transparent);
            ring.setOutlineColor(col);
            ring.setOutlineThickness(1.4f);
            w.draw(ring);
            thickLine(w, {c.x - 8.5f, c.y}, {c.x + 8.5f, c.y}, 1.3f, col);
            thickLine(w, {c.x, c.y - 8.5f}, {c.x, c.y + 8.5f}, 1.3f, col);
            sf::CircleShape mid(4.2f);
            mid.setPosition({c.x - 4.2f, c.y - 8.5f});
            mid.setFillColor(sf::Color::Transparent);
            mid.setOutlineColor(col);
            mid.setOutlineThickness(1.1f);
            w.draw(mid);
            break;
        }
        case GL_SHIELD: {
            sf::ConvexShape s;
            s.setPointCount(6);
            s.setPoint(0, {c.x - 7.f, c.y - 8.f});
            s.setPoint(1, {c.x + 7.f, c.y - 8.f});
            s.setPoint(2, {c.x + 7.f, c.y + 1.f});
            s.setPoint(3, {c.x,      c.y + 9.f});
            s.setPoint(4, {c.x - 7.f, c.y + 1.f});
            s.setPoint(5, {c.x - 7.f, c.y - 8.f});
            s.setFillColor(sf::Color::Transparent);
            s.setOutlineColor(col);
            s.setOutlineThickness(1.5f);
            w.draw(s);
            break;
        }
        case GL_ROUTER: {
            rrect(w, sf::FloatRect({c.x - 8.f, c.y - 2.f}, {16.f, 9.f}), 2.5f,
                  sf::Color::Transparent, col, 1.5f);
            thickLine(w, {c.x - 5.f, c.y - 2.f}, {c.x - 7.5f, c.y - 8.f}, 1.3f, col);
            thickLine(w, {c.x + 5.f, c.y - 2.f}, {c.x + 7.5f, c.y - 8.f}, 1.3f, col);
            rrect(w, sf::FloatRect({c.x - 8.6f, c.y - 9.4f}, {2.2f, 2.2f}), 1.1f, col);
            rrect(w, sf::FloatRect({c.x + 6.4f, c.y - 9.4f}, {2.2f, 2.2f}), 1.1f, col);
            break;
        }
        case GL_SERVER: {
            for (int i = 0; i < 3; i++) {
                float y = c.y - 8.f + i * 6.5f;
                rrect(w, sf::FloatRect({c.x - 9.f, y}, {18.f, 4.6f}), 1.6f,
                      sf::Color::Transparent, col, 1.3f);
                rrect(w, sf::FloatRect({c.x + 5.4f, y + 1.5f}, {1.8f, 1.8f}), 0.9f, col);
            }
            break;
        }
        default: {  // GL_MONITOR
            rrect(w, sf::FloatRect({c.x - 9.f, c.y - 8.f}, {18.f, 12.5f}), 2.5f,
                  sf::Color::Transparent, col, 1.5f);
            thickLine(w, {c.x, c.y + 4.5f}, {c.x, c.y + 8.f}, 1.4f, col);
            thickLine(w, {c.x - 5.f, c.y + 8.2f}, {c.x + 5.f, c.y + 8.2f}, 1.4f, col);
            break;
        }
    }
}

} // namespace

// ============================================================== lifecycle

bool Gui::init(const Graph* network) {
    graph = network;

    bool okReg  = fontReg.openFromFile("assets/fonts/JetBrainsMono-Regular.ttf");
    bool okMed  = fontMed.openFromFile("assets/fonts/JetBrainsMono-Medium.ttf");
    bool okBold = fontBold.openFromFile("assets/fonts/JetBrainsMono-Bold.ttf");
    bool okDisp = fontDisp.openFromFile("assets/fonts/SpaceGrotesk-Bold.ttf");
    bool okDMed = fontDispMed.openFromFile("assets/fonts/SpaceGrotesk-Medium.ttf");
    if (!okReg && !okMed && !okBold && !okDisp && !okDMed) return false;

    // graceful fallbacks so a missing file never breaks the layout
    if (!okReg)  { bool okConsola = fontReg.openFromFile("assets/fonts/consola.ttf");
                   (void)okConsola; }
    if (!okMed)  fontMed  = okReg ? fontReg : fontBold;
    if (!okBold) fontBold = fontMed;
    if (!okDisp) fontDisp = fontBold;
    if (!okDMed) fontDispMed = fontDisp;

    stats = GuiStats{};
    analysis = AttackAnalysis{};
    hasAnalysis = false;
    analysisIncident = false;
    analysisAnim = 0.f;
    feedCount = 0;
    priorityCount = 0;
    hoveredNode = -1;
    selectedNode = -1;
    speedThumb = 0.f;
    feedFlash = 0.f;
    shakeTime = 0.f;
    shakeX = shakeY = 0.f;
    animTime = 0.f;
    bootTime = 0.f;
    bootFade = 1.f;
    rippleCount = 0;
    toastCount = 0;
    cmdHead = cmdCount = 0;
    reportRequest = false;
    mousePos = {LOGICAL_W * 0.5f, LOGICAL_H * 0.5f};
    mouseParallax = {0.f, 0.f};
    for (int i = 0; i < RECENT_ALERTS; i++) feedAnim[i] = 1e9f;
    for (int i = 0; i < 8; i++) statRoll[i] = 0.f;
    for (int i = 0; i < 12; i++) { ripples[i].age = 5.f; ripples[i].x = ripples[i].y = 0.f;
                                   ripples[i].color = COL_ACC; }
    for (int i = 0; i < 3; i++) { toasts[i].text[0] = '\0'; toasts[i].age = 1e9f; toastY[i] = 0.f; }

    // ------------------------------------------------------- static ambience
    // helper: one vertex (SFML 3 Vertex is an aggregate - no 2-arg ctor)
    auto mk = [](float x, float y, sf::Color c) {
        sf::Vertex v;
        v.position = {x, y};
        v.color = c;
        v.texCoords = {0.f, 0.f};
        return v;
    };

    // central lift: 26 horizontal strips with a soft sine alpha profile
    // (SFML 3 has no Quads - each strip is two triangles)
    lift = sf::VertexArray(sf::PrimitiveType::Triangles, 26 * 6);
    for (int i = 0; i < 26; i++) {
        float y0 = LOGICAL_H * i / 26.f, y1 = LOGICAL_H * (i + 1) / 26.f;
        float prof = std::sin(3.1415926f * (i + 0.5f) / 26.f);
        sf::Color lc(255, 255, 255, static_cast<std::uint8_t>(3.f + 9.f * prof));  // ~3% lift
        size_t b = static_cast<size_t>(i) * 6;
        lift[b + 0] = mk(0.f, y0, lc);
        lift[b + 1] = mk(LOGICAL_W, y0, lc);
        lift[b + 2] = mk(LOGICAL_W, y1, lc);
        lift[b + 3] = mk(0.f, y0, lc);
        lift[b + 4] = mk(LOGICAL_W, y1, lc);
        lift[b + 5] = mk(0.f, y1, lc);
    }

    // vignette: dark gradients on all four edges
    vignette = sf::VertexArray(sf::PrimitiveType::Triangles, 32 * 6);
    int vi = 0;
    auto addStrip = [&](sf::Vector2f a, sf::Vector2f b, sf::Vector2f c2, sf::Vector2f d,
                        unsigned a0, unsigned a1) {
        sf::Color cA(0, 0, 0, static_cast<std::uint8_t>(a0));
        sf::Color cB(0, 0, 0, static_cast<std::uint8_t>(a1));
        size_t o = static_cast<size_t>(vi) * 6;
        vignette[o + 0] = mk(a.x,  a.y,  cA);
        vignette[o + 1] = mk(b.x,  b.y,  cB);
        vignette[o + 2] = mk(c2.x, c2.y, cB);
        vignette[o + 3] = mk(a.x,  a.y,  cA);
        vignette[o + 4] = mk(c2.x, c2.y, cB);
        vignette[o + 5] = mk(d.x,  d.y,  cA);
        vi++;
    };
    const float ED = 90.f;
    for (int i = 0; i < 8; i++) {
        float t0 = i / 8.f, t1 = (i + 1) / 8.f;
        unsigned a0 = static_cast<unsigned>(46 * (1.f - t0)), a1 = static_cast<unsigned>(46 * (1.f - t1));
        addStrip({0.f, ED * t0}, {LOGICAL_W, ED * t0}, {LOGICAL_W, ED * t1}, {0.f, ED * t1}, a0, a1);                       // top
        addStrip({0.f, LOGICAL_H - ED * t1}, {LOGICAL_W, LOGICAL_H - ED * t1},
                 {LOGICAL_W, LOGICAL_H - ED * t0}, {0.f, LOGICAL_H - ED * t0}, a1, a0);                                     // bottom
        addStrip({ED * t0, 0.f}, {ED * t1, 0.f}, {ED * t1, LOGICAL_H}, {ED * t0, LOGICAL_H}, a0, a1);                       // left
        addStrip({LOGICAL_W - ED * t1, 0.f}, {LOGICAL_W - ED * t0, 0.f},
                 {LOGICAL_W - ED * t0, LOGICAL_H}, {LOGICAL_W - ED * t1, LOGICAL_H}, a1, a0);                               // right
    }

    // film grain (one-time noise texture)
    {
        std::vector<std::uint8_t> px(static_cast<size_t>(LOGICAL_W) * static_cast<size_t>(LOGICAL_H) * 4u);
        unsigned seed = 12345u;
        for (size_t i = 0; i < px.size(); i += 4) {
            seed = seed * 1664525u + 1013904223u;
            std::uint8_t n = static_cast<std::uint8_t>((seed >> 24) & 0xFFu);
            px[i] = px[i + 1] = px[i + 2] = n;
            px[i + 3] = 9u;                                   // very low alpha
        }
        sf::Image img({static_cast<unsigned>(LOGICAL_W), static_cast<unsigned>(LOGICAL_H)}, px.data());
        if (grainTex.loadFromImage(img)) {
            grain.emplace(grainTex);
            grain->setPosition({0.f, 0.f});
        }
    }

    computeLayout();

    // footer buttons (right-aligned cluster)
    const float by = 806.f, bh = 40.f;
    float bx = 1564.f;
    struct BDef { float w; int action; const char* label; };
    const BDef defs[4] = {
        {150.f, 4, "SAVE REPORT"},
        {110.f, 3, "UNDO"},
        {150.f, 2, "QUARANTINE"},
        {124.f, 0, "PAUSE"},
    };
    for (int i = 0; i < 4; i++) {
        bx -= defs[i].w;
        buttons[i].rect = sf::FloatRect({bx, by}, {defs[i].w, bh});
        buttons[i].action = defs[i].action;
        std::snprintf(buttons[i].label, sizeof(buttons[i].label), "%s", defs[i].label);
        buttons[i].enabled = true;
        buttons[i].hover = false;
        bx -= 12.f;
    }
    // header speed cells
    for (int i = 0; i < 4; i++)
        speedCell[i] = sf::FloatRect({1244.f + i * 48.f, 31.f}, {46.f, 26.f});

    return true;
}

// BFS-depth columns, rows at 128px pitch - reproduces the approved map layout
// for the demo network and stays correct for any graph. Time: O(V + E)
void Gui::computeLayout() {
    const float margin = 24.f;
    const float gap = 16.f;
    const float contentTop = 108.f;
    const float contentBottom = 744.f;
    const float contentHeight = contentBottom - contentTop;
    const float sidebarWidth = 536.f;
    const float mapWidth = LOGICAL_W - margin * 2.f - gap - sidebarWidth;
    const float feedHeight = 426.f;

    mapRect = sf::FloatRect({margin, contentTop}, {mapWidth, contentHeight});
    feedRect = sf::FloatRect({margin + mapWidth + gap, contentTop},
                             {sidebarWidth, feedHeight});
    inspectRect = sf::FloatRect({margin + mapWidth + gap, contentTop + feedHeight + gap},
                                {sidebarWidth, contentHeight - feedHeight - gap});

    const int n = graph ? graph->nodeCount() : 0;
    for (int i = 0; i < MAX_NODES; i++) {
        nodePos[i] = {mapRect.position.x + mapRect.size.x * 0.5f,
                      mapRect.position.y + mapRect.size.y * 0.5f};
        nodeDepth[i] = -1;
        nodePulse[i] = 0.f;
        nodePulseCol[i] = COL_ACC;
    }
    if (n <= 0) return;

    // simple BFS from node 0 (the Internet device in the demo data)
    int order[MAX_NODES], qh = 0, qt = 0, depth[MAX_NODES];
    bool seen[MAX_NODES] = {false};
    order[qt] = 0; depth[qt] = 0; qt++;
    seen[0] = true;
    int maxDepth = 0;
    while (qh < qt) {
        int v = order[qh];
        int dv = depth[qh];
        qh++;
        nodeDepth[v] = dv;
        if (dv > maxDepth) maxDepth = dv;
        for (const LinkedList<Edge>::Node* p = graph->neighbors(v).head(); p; p = p->next) {
            int to = p->data.to;
            if (!seen[to]) {
                seen[to] = true;
                order[qt] = to;
                depth[qt] = dv + 1;
                qt++;
            }
        }
    }
    // disconnected leftovers go into their own column so nothing is offscreen
    for (int i = 0; i < n; i++) {
        if (!seen[i]) {
            order[qt] = i;
            depth[qt] = maxDepth + 1;
            qt++;
        }
    }
    if (maxDepth < 1) maxDepth = 1;

    const float cx = mapRect.position.x + mapRect.size.x * 0.5f;
    const float cy = mapRect.position.y + mapRect.size.y * 0.5f - 6.f;
    const float spacing = (maxDepth >= 4) ? 196.f : (760.f / maxDepth);
    for (int i = 0; i < qt; i++) {
        int v = order[i], dv = depth[i];
        // count column size and index for the row
        int colCount = 0, colIdx = 0;
        for (int j = 0; j < qt; j++) {
            if (depth[j] == dv) {
                if (j < i) colIdx++;
                colCount++;
            }
        }
        float x = cx + (static_cast<float>(dv) - maxDepth * 0.5f) * spacing;
        float y = cy + (static_cast<float>(colIdx) - (colCount - 1) * 0.5f) * 128.f;
        nodePos[v] = {x, y};
    }
}

// ============================================================== engine -> GUI

void Gui::pushAlert(const Alert& a) {
    if (feedCount < RECENT_ALERTS) {
        feed[feedCount] = a;
        feedAnim[feedCount] = 0.f;
        feedCount++;
    } else {
        for (int i = 0; i < RECENT_ALERTS - 1; i++) {
            feed[i] = feed[i + 1];
            feedAnim[i] = feedAnim[i + 1];
        }
        feed[RECENT_ALERTS - 1] = a;
        feedAnim[RECENT_ALERTS - 1] = 0.f;
    }

    // impact feedback on the target tile
    if (a.targetNode >= 0 && a.targetNode < graph->nodeCount()) {
        nodePulse[a.targetNode] = 1e-6f;                 // triggers a ring animation
        nodePulseCol[a.targetNode] = sevColor(a.severity);
    }
    if (a.severity == SEV_CRITICAL) {
        feedFlash = 1e-6f;                               // edge pulse + micro shake
        shakeTime = 1e-6f;
    }
}

void Gui::setPriority(const Alert* top, int n) {
    priorityCount = (n > 3) ? 3 : n;
    for (int i = 0; i < priorityCount; i++) priorityTop[i] = top[i];
}

void Gui::setAnalysis(const AttackAnalysis& a, bool incident) {
    analysis = a;
    hasAnalysis = true;
    analysisIncident = incident;
    analysisAnim = 1e-6f;
}

void Gui::clearAnalysis() {
    hasAnalysis = false;
    selectedNode = -1;
}

void Gui::toast(const char* msg) {
    for (int i = 0; i < 2; i++) {
        toasts[i] = toasts[i + 1];
        toastY[i] = toastY[i + 1];
    }
    std::snprintf(toasts[2].text, sizeof(toasts[2].text), "%s", msg);
    toasts[2].age = 0.f;
    toastY[2] = 0.f;
    if (toastCount < 3) toastCount++;
}

void Gui::setStats(const GuiStats& s) { stats = s; }

// ============================================================== input

void Gui::setSpeedIndex(int idx) {
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    stats.speedIndex = idx;
}

void Gui::selectNode(int node) {
    selectedNode = node;
    pushCommand(CMD_SELECT_NODE, node);
}

void Gui::pushCommand(int type, int node) {
    if (cmdCount >= 8) return;
    GuiCommand& c = cmdQueue[(cmdHead + cmdCount) % 8];
    c.type = type;
    c.node = node;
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

void Gui::spawnRipple(float x, float y, sf::Color c) {
    if (rippleCount >= 12) rippleCount = 0;
    GuiRipple& r = ripples[rippleCount++];
    r.x = x; r.y = y; r.age = 0.f; r.color = c;
}

void Gui::handleEvent(const sf::Event& e, const sf::RenderWindow& window) {
    if (const auto* mm = e.getIf<sf::Event::MouseMoved>()) {
        mousePos = window.mapPixelToCoords(mm->position);
        hoveredNode = -1;
        for (int i = 0; i < graph->nodeCount(); i++) {
            sf::Vector2f d = mousePos - nodePos[i];
            if (d.x * d.x + d.y * d.y < 38.f * 38.f) hoveredNode = i;
        }
        for (int i = 0; i < 4; i++)
            buttons[i].hover = buttons[i].rect.contains(mousePos);
    }
    else if (const auto* mb = e.getIf<sf::Event::MouseButtonPressed>()) {
        if (mb->button != sf::Mouse::Button::Left) return;
        mousePos = window.mapPixelToCoords(mb->position);

        if (bootTime < BOOT_LEN) {                       // click skips the intro
            bootTime = BOOT_LEN;
            return;
        }
        spawnRipple(mousePos.x, mousePos.y, COL_ACC);

        for (int i = 0; i < 4; i++) {
            if (speedCell[i].contains(mousePos)) {
                setSpeedIndex(i);
                return;
            }
        }
        for (int i = 0; i < 4; i++) {
            if (!buttons[i].hover && !buttons[i].rect.contains(mousePos)) continue;
            switch (buttons[i].action) {
                case 0: pushCommand(CMD_TOGGLE_PAUSE, 0); break;
                case 2: if (selectedNode >= 0) pushCommand(CMD_QUARANTINE, selectedNode); break;
                case 3: pushCommand(CMD_UNDO, 0); break;
                case 4: reportRequest = true; break;
                default: break;
            }
            return;
        }
        for (int i = 0; i < graph->nodeCount(); i++) {
            sf::Vector2f d = mousePos - nodePos[i];
            if (d.x * d.x + d.y * d.y < 34.f * 34.f) {
                selectNode(i);
                return;
            }
        }
    }
}

// ============================================================== frame

void Gui::update(float dt) {
    animTime += dt;

    if (bootTime < BOOT_LEN) {
        bootTime += dt;
    } else if (bootFade > 0.f) {
        bootFade = clampf(bootFade - dt * 2.6f, 0.f, 1.f);
    }

    // eased speed thumb + rolling counters
    speedThumb += (stats.speedIndex - speedThumb) * clampf(dt * 10.f, 0.f, 1.f);
    const int counts[4] = {
        [&] { int c = 0; for (int i = 0; i < graph->nodeCount(); i++) if (graph->node(i).status == STATUS_SAFE) c++; return c; }(),
        [&] { int c = 0; for (int i = 0; i < graph->nodeCount(); i++) if (graph->node(i).status == STATUS_SUSPICIOUS) c++; return c; }(),
        [&] { int c = 0; for (int i = 0; i < graph->nodeCount(); i++) if (graph->node(i).status == STATUS_INFECTED) c++; return c; }(),
        [&] { int c = 0; for (int i = 0; i < graph->nodeCount(); i++) if (graph->node(i).status == STATUS_QUARANTINED) c++; return c; }(),
    };
    for (int i = 0; i < 4; i++)
        statRoll[i] += (counts[i] - statRoll[i]) * clampf(dt * 6.f, 0.f, 1.f);
    float frac = (stats.logsTotal > 0)
               ? static_cast<float>(stats.logsDone) / stats.logsTotal : 0.f;
    statRoll[4] += (frac - statRoll[4]) * clampf(dt * 4.f, 0.f, 1.f);

    // per-node pulse rings
    for (int i = 0; i < MAX_NODES; i++)
        if (nodePulse[i] > 0.f) {
            nodePulse[i] += dt;
            if (nodePulse[i] > 1.2f) nodePulse[i] = 0.f;
        }
    // feed row slides + alert flash + shake decay
    for (int i = 0; i < RECENT_ALERTS; i++)
        if (feedAnim[i] < 1e8f) feedAnim[i] += dt;
    if (feedFlash > 0.f) {
        feedFlash += dt;
        if (feedFlash > 1.1f) feedFlash = 0.f;
    }
    if (shakeTime > 0.f) {
        shakeTime += dt;
        float k = clampf(1.f - shakeTime / 0.32f, 0.f, 1.f);
        shakeX = std::sin(shakeTime * 71.f) * 3.4f * k;
        shakeY = std::cos(shakeTime * 63.f) * 2.2f * k;
        if (shakeTime >= 0.32f) { shakeTime = 0.f; shakeX = shakeY = 0.f; }
    }
    if (analysisAnim > 0.f) {
        analysisAnim += dt;
        if (analysisAnim > 1.f) analysisAnim = 1.f;
    }
    for (int i = 0; i < 3; i++) if (toasts[i].age < 1e8f && toastCount > 0) toasts[i].age += dt;
    for (int i = 0; i < 12; i++) if (ripples[i].age < 5.f) ripples[i].age += dt;

    // mouse parallax for the dot grid
    mouseParallax.x += ((mousePos.x / LOGICAL_W - 0.5f) * 6.f - mouseParallax.x) * clampf(dt * 3.f, 0.f, 1.f);
    mouseParallax.y += ((mousePos.y / LOGICAL_H - 0.5f) * 6.f - mouseParallax.y) * clampf(dt * 3.f, 0.f, 1.f);
}

// ============================================================== drawing

void Gui::draw(sf::RenderWindow& window) {
    // canvas + ambience
    window.clear(COL_BG);
    window.draw(lift);
    drawAmbience(window);

    sf::View base = window.getView();
    sf::View shakeView = base;
    shakeView.move({shakeX, shakeY});
    window.setView(shakeView);

    drawHeader(window);
    drawMap(window);
    drawFeed(window);
    drawInspector(window);
    drawFooter(window);
    drawToasts(window);

    // alert edge flash (red vignette breathing)
    if (feedFlash > 0.f) {
        float k = (feedFlash < 0.5f) ? feedFlash * 2.f : (1.1f - feedFlash) * 1.66f;
        unsigned a = static_cast<unsigned>(36.f * clampf(k, 0.f, 1.f));
        sf::RectangleShape top({LOGICAL_W, 46.f});
        top.setFillColor(withA(COL_INF, a));
        top.setPosition({0.f, 0.f});
        window.draw(top);
        sf::RectangleShape bot({LOGICAL_W, 46.f});
        bot.setFillColor(withA(COL_INF, a));
        bot.setPosition({0.f, LOGICAL_H - 46.f});
        window.draw(bot);
        sf::RectangleShape lef({46.f, LOGICAL_H});
        lef.setFillColor(withA(COL_INF, a));
        lef.setPosition({0.f, 0.f});
        window.draw(lef);
        sf::RectangleShape rig({46.f, LOGICAL_H});
        rig.setFillColor(withA(COL_INF, a));
        rig.setPosition({LOGICAL_W - 46.f, 0.f});
        window.draw(rig);
    }

    // click ripples
    for (int i = 0; i < 12; i++) {
        const GuiRipple& r = ripples[i];
        if (r.age <= 0.f || r.age >= 0.7f) continue;
        float t = r.age / 0.7f;
        float radius = 6.f + 42.f * easeOutCubic(t);
        sf::CircleShape ring(radius);
        ring.setPosition({r.x - radius, r.y - radius});
        ring.setFillColor(sf::Color::Transparent);
        ring.setOutlineColor(withA(r.color, static_cast<unsigned>(120.f * (1.f - t))));
        ring.setOutlineThickness(1.6f);
        window.draw(ring);
    }

    if (grain) window.draw(*grain);
    window.setView(base);

    if (bootFade > 0.f) drawBoot(window);
}

void Gui::drawAmbience(sf::RenderWindow& window) {
    window.draw(vignette);

    // slow scan sweep across the map panel (faint)
    float sweepT = std::fmod(animTime, 9.f);
    if (sweepT < 2.2f && bootFade <= 0.f) {
        float x = mapRect.position.x - 120.f + (mapRect.size.x + 240.f) * (sweepT / 2.2f);
        for (int i = 0; i < 8; i++) {
            float x0 = x + i * 14.f;
            if (x0 < mapRect.position.x || x0 > mapRect.position.x + mapRect.size.x) continue;
            sf::RectangleShape s({14.f, mapRect.size.y});
            s.setPosition({x0, mapRect.position.y});
            s.setFillColor(withA(COL_ACC, static_cast<unsigned>(10.f - i)));
            window.draw(s);
        }
    }
}

void Gui::drawBoot(sf::RenderWindow& window) {
    float fade = bootFade * (bootTime < BOOT_LEN ? 1.f : bootFade);
    auto bootAlpha = [&](float delay) {
        return static_cast<unsigned>(255.f * clampf((bootTime - delay) / 0.55f, 0.f, 1.f) * fade);
    };
    // dim the world behind
    sf::RectangleShape dim({LOGICAL_W, LOGICAL_H});
    dim.setFillColor(sf::Color(10, 10, 12, static_cast<std::uint8_t>(225 * fade)));
    window.draw(dim);

    const float cx = LOGICAL_W * 0.5f;

    // shield mark
    unsigned aShield = bootAlpha(0.05f);
    float scale = lerpf(1.18f, 1.f, easeOutBack(clampf(bootTime / 0.7f, 0.f, 1.f)));
    sf::Vector2f sc(cx, 268.f);
    sf::Color shc = withA(COL_ACC, aShield);
    float sw = 20.f * scale, sh = 24.f * scale;
    sf::ConvexShape s;
    s.setPointCount(6);
    s.setPoint(0, {sc.x - sw, sc.y - sh});
    s.setPoint(1, {sc.x + sw, sc.y - sh});
    s.setPoint(2, {sc.x + sw, sc.y + sh * 0.35f});
    s.setPoint(3, {sc.x,      sc.y + sh * 1.15f});
    s.setPoint(4, {sc.x - sw, sc.y + sh * 0.35f});
    s.setPoint(5, {sc.x - sw, sc.y - sh});
    s.setFillColor(sf::Color::Transparent);
    s.setOutlineColor(shc);
    s.setOutlineThickness(2.4f);
    window.draw(s);
    sf::CircleShape dot(4.f * scale);
    dot.setPosition({sc.x - 4.f * scale, sc.y - 6.f * scale});
    dot.setFillColor(shc);
    window.draw(dot);

    textAt(window, fontDisp, 40, "CyberGuard", withA(COL_TXT, bootAlpha(0.22f)), cx, 322.f, 'c');
    textAt(window, fontReg, 10, "NETWORK DEFENSE CONSOLE",
           withA(COL_FAINT, bootAlpha(0.38f)), cx, 380.f, 'c', 3.2f);

    // progress bar + counter
    unsigned aBar = bootAlpha(0.5f);
    float prog = clampf(bootTime / (BOOT_LEN * 0.72f), 0.f, 1.f);
    prog = smooth01(prog);
    rrect(window, sf::FloatRect({cx - 150.f, 424.f}, {300.f, 3.f}), 1.5f,
          withA(COL_LINE, aBar));
    if (prog > 0.01f) {
        rrect(window, sf::FloatRect({cx - 150.f, 424.f}, {300.f * prog, 3.f}), 1.5f,
              withA(COL_ACC, aBar));
        // shimmer streak on the fill
        float sx = cx - 150.f + std::fmod(animTime * 160.f, 340.f) - 20.f;
        if (sx > cx - 150.f && sx < cx - 150.f + 300.f * prog) {
            rrect(window, sf::FloatRect({sx, 424.f}, {26.f, 3.f}), 1.5f,
                  withA(COL_TXT, static_cast<unsigned>(aBar * 0.5f)));
        }
    }
    char pct[8];
    std::snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(prog * 100.f));
    textAt(window, fontMed, 10, pct, withA(COL_DIM, bootAlpha(0.55f)), cx, 442.f, 'c', 1.4f);

    char meta[96];
    std::snprintf(meta, sizeof(meta), "%d entries  ·  %d devices  ·  %d links  ·  4 rules",
                  stats.logsTotal, graph->nodeCount(), graph->edgeCount());
    textAt(window, fontReg, 9, meta, withA(COL_FAINT, bootAlpha(0.7f)), cx, 486.f, 'c', 1.8f);
    textAt(window, fontReg, 8.5, "CLICK TO SKIP", withA(COL_FAINT, bootAlpha(0.9f)),
           cx, 826.f, 'c', 2.6f);
}

void Gui::drawHeader(sf::RenderWindow& window) {
    // shield mark
    sf::Color accA = COL_ACC;
    sf::ConvexShape s;
    s.setPointCount(6);
    s.setPoint(0, {40.f, 24.f});
    s.setPoint(1, {62.f, 24.f});
    s.setPoint(2, {62.f, 50.f});
    s.setPoint(3, {51.f, 64.f});
    s.setPoint(4, {40.f, 50.f});
    s.setPoint(5, {40.f, 24.f});
    s.setFillColor(withA(COL_PANEL2, 255));
    s.setOutlineColor(accA);
    s.setOutlineThickness(1.8f);
    window.draw(s);
    sf::CircleShape dot(3.4f);
    dot.setPosition({47.6f, 36.6f});
    dot.setFillColor(accA);
    window.draw(dot);

    textAt(window, fontDisp, 21, "CyberGuard", COL_TXT, 76.f, 28.f, 'l');
    thickLine(window, {214.f, 26.f}, {214.f, 62.f}, 1.f, COL_LINE2);
    textAt(window, fontReg, 8.5, "NETWORK DEFENSE CONSOLE", COL_FAINT, 230.f, 42.f, 'l', 3.f);

    // T+ clock
    char clock[24];
    int t = static_cast<int>(stats.simTime);
    std::snprintf(clock, sizeof(clock), "T+ %02d:%02d:%02d", t / 3600, (t / 60) % 60, t % 60);
    textAt(window, fontMed, 12, clock, COL_DIM, 1198.f, 38.f, 'r', 1.1f);

    // speed segmented control (animated thumb)
    rrect(window, sf::FloatRect({1244.f, 31.f}, {190.f, 26.f}), 7.f, COL_PANEL, COL_LINE, 1.f);
    float tx = 1246.f + speedThumb * 48.f;
    rrect(window, sf::FloatRect({tx, 33.f}, {46.f, 22.f}), 6.f, COL_PANEL2, COL_LINE2, 1.f);
    static const char* speeds[4] = {"1x", "2x", "4x", "8x"};
    for (int i = 0; i < 4; i++) {
        bool active = (stats.speedIndex == i);
        textMid(window, fontMed, 9.5, speeds[i], active ? COL_TXT : COL_FAINT,
                1244.f + 23.f + i * 48.f, 44.f, 'c', 1.f);
    }

    // status badge with breathing dot
    const char* stLabel = "STREAMING";
    sf::Color stCol = COL_SAFE;
    if (!stats.streaming && stats.logsDone >= stats.logsTotal && stats.logsTotal > 0) {
        stLabel = "COMPLETE";
        stCol = COL_QUAR;
    } else if (stats.paused) {
        stLabel = "PAUSED";
        stCol = COL_SUSP;
    }
    float bw = 104.f;
    rrect(window, sf::FloatRect({1576.f - bw, 26.f}, {bw, 24.f}), 7.f,
          mix(stCol, COL_PANEL, 0.86f), mix(stCol, COL_PANEL, 0.55f), 1.f);
    float breathe = 0.5f + 0.5f * std::sin(animTime * 3.1f);
    float sr = 3.4f + breathe * 1.1f;
    sf::CircleShape sdot(sr);
    sdot.setPosition({1576.f - bw + 11.f - sr, 38.f - sr});
    sdot.setFillColor(withA(mix(stCol, COL_TXT, 0.25f), 255));
    window.draw(sdot);
    textMid(window, fontMed, 9, stLabel, mix(stCol, COL_TXT, 0.3f),
            1576.f - bw + 26.f, 38.f, 'l', 1.1f);

    // hairline + travelling highlight
    thickLine(window, {0.f, 88.5f}, {LOGICAL_W, 88.5f}, 1.f, COL_LINE);
    float sweepX = std::fmod(animTime * 170.f, LOGICAL_W + 300.f) - 150.f;
    for (int i = 0; i < 12; i++) {
        float x0 = sweepX + i * 13.f;
        sf::RectangleShape seg({13.f, 1.4f});
        seg.setPosition({x0, 88.f});
        seg.setFillColor(withA(COL_TXT, static_cast<unsigned>(13 - i)));
        window.draw(seg);
    }
}

void Gui::drawMap(sf::RenderWindow& window) {
    panel(window, mapRect);
    const float mx = mapRect.position.x, my = mapRect.position.y;
    const float mw = mapRect.size.x, mh = mapRect.size.y;

    textAt(window, fontDispMed, 15, "Network topology", COL_TXT, mx + 20.f, my + 16.f, 'l');
    char meta[64];
    std::snprintf(meta, sizeof(meta), "%d DEVICES  ·  %d LINKS", graph->nodeCount(), graph->edgeCount());
    textAt(window, fontReg, 8.5, meta, COL_FAINT, mx + mw - 20.f, my + 18.f, 'r', 1.6f);
    textAt(window, fontReg, 8.5, stats.paused ? "LIVE GRAPH · PAUSED" : "LIVE GRAPH",
           stats.paused ? COL_SUSP : COL_SAFE, mx + mw - 20.f, my + 34.f, 'r', 1.6f);

    // dot grid (parallax follows the mouse)
    sf::Vector2f par = mouseParallax;
    for (float gy = my + 66.f; gy < my + mh - 44.f; gy += 22.f) {
        for (float gx = mx + 22.f; gx < mx + mw - 18.f; gx += 22.f) {
            sf::RectangleShape d({1.6f, 1.6f});
            d.setPosition({gx + par.x, gy + par.y});
            d.setFillColor(withA(COL_LINE2, 120));
            window.draw(d);
        }
    }

    // ---------------- links: hairline + flow dots + weight chips
    for (int i = 0; i < graph->nodeCount(); i++) {
        for (const LinkedList<Edge>::Node* p = graph->neighbors(i).head(); p; p = p->next) {
            int j = p->data.to;
            if (j < i) continue;                       // draw each undirected edge once
            sf::Vector2f a = nodePos[i], b = nodePos[j];
            sf::Vector2f d = b - a;
            float len = std::sqrt(d.x * d.x + d.y * d.y);
            if (len < 1.f) continue;
            sf::Vector2f u(d.x / len, d.y / len);
            sf::Vector2f a2(a.x + u.x * 34.f, a.y + u.y * 34.f);
            sf::Vector2f b2(b.x - u.x * 34.f, b.y - u.y * 34.f);

            bool cut = (graph->node(i).status == STATUS_QUARANTINED) ||
                       (graph->node(j).status == STATUS_QUARANTINED);
            if (cut) {
                dashedLine(window, a2, b2, 1.2f, withA(COL_QUAR, 130), 5.f, 5.f,
                           std::fmod(animTime * 8.f, 10.f));
            } else {
                thickLine(window, a2, b2, 1.2f, COL_LINE2);
                // two flowing dots per link
                for (int k = 0; k < 2; k++) {
                    float t = std::fmod(animTime * (0.12f + 0.05f * k) + k * 0.5f + i * 0.13f, 1.f);
                    float px = a2.x + (b2.x - a2.x) * t;
                    float py = a2.y + (b2.y - a2.y) * t;
                    float edgeFade = smooth01(clampf(t / 0.12f, 0.f, 1.f)) *
                                     smooth01(clampf((1.f - t) / 0.12f, 0.f, 1.f));
                    sf::CircleShape dot(2.1f);
                    dot.setPosition({px - 2.1f, py - 2.1f});
                    dot.setFillColor(withA(COL_ACC, static_cast<unsigned>(170.f * edgeFade)));
                    window.draw(dot);
                }
            }
            // weight chip at midpoint
            char wtxt[8];
            std::snprintf(wtxt, sizeof(wtxt), "%d", p->data.weight);
            chip(window, fontReg, (a2.x + b2.x) * 0.5f, (a2.y + b2.y) * 0.5f - 7.f,
                 wtxt, COL_DIM, COL_PANEL, COL_LINE, 8.f, 5.5f);
        }
    }

    // ---------------- Dijkstra path (amber, animated)
    if (hasAnalysis && analysis.pathLen > 1) {
        // glow underlay
        for (int k = 0; k + 1 < analysis.pathLen; k++) {
            sf::Vector2f a = nodePos[analysis.path[k]], b = nodePos[analysis.path[k + 1]];
            thickLine(window, a, b, 5.5f, withA(COL_PATH, 34));
        }
        for (int k = 0; k + 1 < analysis.pathLen; k++) {
            sf::Vector2f a = nodePos[analysis.path[k]], b = nodePos[analysis.path[k + 1]];
            sf::Vector2f d = b - a;
            float len = std::sqrt(d.x * d.x + d.y * d.y);
            if (len < 1.f) continue;
            sf::Vector2f u(d.x / len, d.y / len);
            sf::Vector2f a2(a.x + u.x * 30.f, a.y + u.y * 30.f);
            sf::Vector2f b2(b.x - u.x * 30.f, b.y - u.y * 30.f);
            dashedLine(window, a2, b2, 2.2f, COL_PATH, 9.f, 7.f,
                       std::fmod(animTime * 42.f, 16.f));
            // chevrons riding the segment
            for (float ct = 0.3f; ct <= 0.75f; ct += 0.45f) {
                sf::Vector2f cp(a2.x + (b2.x - a2.x) * ct, a2.y + (b2.y - a2.y) * ct);
                chevron(window, cp, u, 8.f, withA(COL_PATH, 210));
            }
        }
        // summary chip near the path midpoint
        int midSeg = analysis.pathLen / 2;
        if (midSeg > 0 && midSeg < analysis.pathLen) {
            sf::Vector2f a = nodePos[analysis.path[midSeg - 1]];
            sf::Vector2f b = nodePos[analysis.path[midSeg]];
            char ltxt[40];
            std::snprintf(ltxt, sizeof(ltxt), "%d / %d HOPS", analysis.pathCost, analysis.pathLen - 1);
            chip(window, fontMed, (a.x + b.x) * 0.5f + 14.f, (a.y + b.y) * 0.5f - 26.f,
                 ltxt, COL_PATH, withA(COL_PATH, 26), withA(COL_PATH, 120), 8.5f, 8.f);
        }
    }

    // ---------------- nodes
    for (int i = 0; i < graph->nodeCount(); i++) {
        const DeviceInfo& dev = graph->node(i);
        sf::Vector2f pos = nodePos[i];
        sf::Color stCol = statusColor(dev.status);

        // blast-reach rings (breathing dashed circles)
        if (hasAnalysis) {
            bool inReach = false;
            for (int k = 0; k < analysis.reachCount; k++) {
                if (analysis.reach[k] == i) { inReach = true; break; }
            }
            bool isSource = (analysis.source == i);
            if (inReach || isSource) {
                sf::Color ringCol = analysisIncident ? COL_INF : COL_ACC;
                float breath = 1.4f * std::sin(animTime * 2.3f + i * 0.7f);
                dashedCircle(window, pos, 36.f + breath, withA(ringCol, 84), 1.3f, 0.62f,
                             animTime * 0.22f + i);
                if (isSource)
                    dashedCircle(window, pos, 46.f + breath, withA(ringCol, 46), 1.f, 0.5f,
                                 -animTime * 0.18f);
            }
        }
        // selection ring (rotating)
        if (selectedNode == i) {
            dashedCircle(window, pos, 42.f, withA(COL_ACC, 150), 1.6f, 0.58f, animTime * 0.9f);
        }
        // pulse ring from an alert
        if (nodePulse[i] > 0.f) {
            float t = nodePulse[i] / 1.2f;
            sf::CircleShape ring(30.f + 40.f * easeOutCubic(t));
            ring.setPosition({pos.x - ring.getRadius(), pos.y - ring.getRadius()});
            ring.setFillColor(sf::Color::Transparent);
            ring.setOutlineColor(withA(nodePulseCol[i], static_cast<unsigned>(130.f * (1.f - t))));
            ring.setOutlineThickness(1.8f);
            window.draw(ring);
        }

        // contact shadow + tile
        sf::CircleShape shadow(30.f);
        shadow.setPosition({pos.x - 30.f, pos.y - 22.f});
        shadow.setScale({1.f, 0.42f});
        shadow.setFillColor(sf::Color(0, 0, 0, 60));
        window.draw(shadow);

        bool hover = (hoveredNode == i);
        sf::Color tileFill = hover ? mix(COL_PANEL2, COL_TXT, 0.05f) : COL_PANEL2;
        rrect(window, sf::FloatRect({pos.x - 26.f, pos.y - 26.f}, {52.f, 52.f}), 12.f,
              tileFill, hover ? mix(COL_LINE2, COL_TXT, 0.18f) : COL_LINE2,
              (selectedNode == i) ? 1.8f : 1.1f);

        drawGlyph(window, pos, glyphFor(dev.name),
                  hover ? mix(stCol, COL_TXT, 0.25f) : stCol);

        // status dot (breathing)
        float breathe = 0.5f + 0.5f * std::sin(animTime * 2.6f + i * 1.3f);
        sf::CircleShape sd(3.f + breathe * 0.8f);
        sd.setPosition({pos.x + 26.f - 11.f - 3.f - breathe * 0.8f,
                        pos.y - 26.f + 8.f - 3.f - breathe * 0.8f});
        sd.setFillColor(stCol);
        window.draw(sd);

        // hop badge (BFS distance) + CRIT chip, popping in
        if (hasAnalysis) {
            for (int k = 0; k < analysis.reachCount; k++) {
                if (analysis.reach[k] != i) continue;
                char h[8];
                std::snprintf(h, sizeof(h), "H%d", analysis.hops[k]);
                float pop = easeOutBack(analysisAnim);
                chip(window, fontMed, pos.x + 30.f, pos.y - 34.f - (1.f - pop) * 8.f, h,
                     mix(COL_ACC, COL_TXT, 0.25f), withA(COL_ACC, 30), withA(COL_ACC, 90),
                     8.f, 6.5f);
            }
        }
        if (dev.critical) {
            chip(window, fontMed, pos.x - 30.f, pos.y - 34.f, "CRIT",
                 COL_PATH, withA(COL_PATH, 26), withA(COL_PATH, 110), 8.f, 6.5f, false);
        }

        // label plates (type punches through rings)
        char ip[20];
        ipToString(dev.ip, ip);
        float nw = textW(fontMed, 12, dev.name);
        float iw = textW(fontReg, 8.5, ip);
        rrect(window, sf::FloatRect({pos.x - nw * 0.5f - 7.f, pos.y + 30.f}, {nw + 14.f, 21.f}),
              5.f, sf::Color(12, 12, 15, 225));
        rrect(window, sf::FloatRect({pos.x - iw * 0.5f - 6.f, pos.y + 49.f}, {iw + 12.f, 15.f}),
              4.f, sf::Color(12, 12, 15, 210));
        textAt(window, fontMed, 12, dev.name, COL_TXT, pos.x, pos.y + 33.f, 'c');
        textAt(window, fontReg, 8.5, ip, COL_FAINT, pos.x, pos.y + 51.f, 'c');
    }

    // ---------------- legend
    float ly = my + mh - 26.f;
    float lx = mx + 22.f;
    struct Leg { sf::Color c; const char* t; };
    const Leg legs[5] = {
        {COL_SAFE, "SAFE"}, {COL_SUSP, "SUSPICIOUS"}, {COL_INF, "INFECTED"},
        {COL_QUAR, "QUARANTINED"}, {COL_PATH, "CRITICAL ASSET"},
    };
    for (int i = 0; i < 5; i++) {
        sf::CircleShape d(3.2f);
        d.setPosition({lx - 3.2f, ly + 3.f});
        d.setFillColor(legs[i].c);
        window.draw(d);
        textMid(window, fontReg, 8, legs[i].t, COL_FAINT, lx + 10.f, ly + 6.f, 'l', 1.4f);
        lx += textW(fontReg, 8, legs[i].t, 1.4f) + 36.f;
    }
    dashedLine(window, {lx, ly + 5.6f}, {lx + 22.f, ly + 5.6f}, 2.f, COL_PATH, 6.f, 5.f, 0.f);
    textMid(window, fontReg, 8, "DIJKSTRA", COL_FAINT, lx + 30.f, ly + 6.f, 'l', 1.4f);
}

void Gui::drawFeed(sf::RenderWindow& window) {
    panel(window, feedRect);
    const float fx = feedRect.position.x, fy = feedRect.position.y;
    const float fw = feedRect.size.x;

    textAt(window, fontDispMed, 15, "Threat feed", COL_TXT, fx + 20.f, fy + 16.f, 'l');
    char meta[40];
    std::snprintf(meta, sizeof(meta), "%d ALERTS", stats.alertCount);
    textAt(window, fontReg, 8.5, meta, COL_FAINT, fx + fw - 20.f, fy + 18.f, 'r', 1.6f);
    textAt(window, fontReg, 8.5, "MIN-HEAP", COL_FAINT, fx + fw - 20.f, fy + 34.f, 'r', 1.6f);

    // ---- top threats (priority queue head)
    textAt(window, fontReg, 8, "TOP THREATS", COL_FAINT, fx + 20.f, fy + 56.f, 'l', 2.2f);
    for (int i = 0; i < priorityCount; i++) {
        float ry = fy + 72.f + i * 26.f;
        char rank[8];
        std::snprintf(rank, sizeof(rank), "#%d", i + 1);
        chip(window, fontMed, fx + 20.f, ry, rank,
             mix(COL_ACC, COL_TXT, 0.35f), withA(COL_ACC, 26), withA(COL_ACC, 80), 8.f, 6.f);
        const Alert& a = priorityTop[i];
        const char* who = (a.targetNode >= 0 && a.targetNode < graph->nodeCount())
                          ? graph->node(a.targetNode).name : "external";
        textMid(window, fontMed, 11, who, COL_TXT, fx + 70.f, ry + 10.f, 'l');
        chip(window, fontMed, fx + fw - 20.f, ry + 1.f, sevName(a.severity),
             mix(sevColor(a.severity), COL_TXT, 0.3f),
             withA(sevColor(a.severity), 26), withA(sevColor(a.severity), 100), 8.f, 7.f, false);
    }

    thickLine(window, {fx + 20.f, fy + 158.f}, {fx + fw - 20.f, fy + 158.f}, 1.f, COL_LINE);

    // ---- recent alerts (chronological, newest at the bottom, slide-in)
    const int VIS = 5;
    int start = (feedCount > VIS) ? feedCount - VIS : 0;
    for (int row = 0; row < VIS; row++) {
        int idx = start + row;
        if (idx >= feedCount) continue;
        float ry = fy + 166.f + row * 52.f;
        feedRow[idx] = sf::FloatRect({fx + 12.f, ry}, {fw - 24.f, 48.f});

        const Alert& a = feed[idx];
        float age = feedAnim[idx];
        float slide = 16.f * (1.f - easeOutCubic(age / 0.45f));
        unsigned alpha = static_cast<unsigned>(255.f * smooth01(clampf(age / 0.3f, 0.f, 1.f)));
        sf::Color cTxt = withA(COL_TXT, alpha);
        sf::Color cFnt = withA(COL_FAINT, alpha);

        bool fresh = (idx == feedCount - 1) && age < 9.f;
        if (fresh) {
            rrect(window, feedRow[idx], 8.f, mix(sevColor(a.severity), COL_PANEL, 0.9f),
                  withA(sevColor(a.severity), 70), 1.f);
        }

        float cx0 = fx + 22.f + slide;
        char tstr[8];
        mmss(a.time, tstr, sizeof(tstr));
        textAt(window, fontReg, 9, tstr, cFnt, cx0, ry + 6.f, 'l', 1.2f);

        // severity dot
        sf::CircleShape sd(3.f);
        sd.setPosition({cx0 - 12.f, ry + 11.f});
        sd.setFillColor(withA(sevColor(a.severity), alpha));
        window.draw(sd);

        textAt(window, fontMed, 11, alertTypeName(a.type), cTxt, cx0, ry + 19.f, 'l', 1.1f);

        char src[20], line[64];
        ipToString(a.srcIP, src);
        const char* who = (a.targetNode >= 0 && a.targetNode < graph->nodeCount())
                          ? graph->node(a.targetNode).name : "external";
        std::snprintf(line, sizeof(line), "%s -> %s", src, who);
        textAt(window, fontReg, 8.5, line, cFnt, cx0, ry + 35.f, 'l');

        chip(window, fontMed, fx + fw - 22.f, ry + 16.f, sevName(a.severity),
             withA(mix(sevColor(a.severity), COL_TXT, 0.3f), alpha),
             withA(sevColor(a.severity), 26), withA(sevColor(a.severity), 100), 8.f, 7.f, false);
        if (fresh) {
            chip(window, fontMed, fx + fw - 22.f - 78.f, ry + 16.f, "NEW",
                 withA(COL_INF, alpha), withA(COL_INF, 22), withA(COL_INF, 90), 8.f, 6.f, false);
        }
        if (row + 1 < VIS && idx + 1 < feedCount)
            thickLine(window, {fx + 22.f, ry + 50.f}, {fx + fw - 22.f, ry + 50.f},
                      1.f, withA(COL_LINE, alpha));
    }
    if (feedCount == 0) {
        textAt(window, fontReg, 10, "Waiting for the capture stream...",
               COL_FAINT, fx + fw * 0.5f, fy + 240.f, 'c', 1.2f);
    }
}

void Gui::drawInspector(sf::RenderWindow& window) {
    panel(window, inspectRect);
    const float ix = inspectRect.position.x, iy = inspectRect.position.y;
    const float iw = inspectRect.size.x, ih = inspectRect.size.y;

    textAt(window, fontDispMed, 13, "Impact assessment", COL_TXT, ix + 20.f, iy + 14.f, 'l');
    if (hasAnalysis && analysisIncident)
        textAt(window, fontReg, 8.5, "ACTIVE INCIDENT", COL_INF, ix + iw - 20.f, iy + 17.f, 'r', 1.8f);
    else if (hasAnalysis)
        textAt(window, fontReg, 8.5, "READ-ONLY", COL_FAINT, ix + iw - 20.f, iy + 17.f, 'r', 1.8f);
    else
        textAt(window, fontReg, 8.5, "NO SELECTION", COL_FAINT, ix + iw - 20.f, iy + 17.f, 'r', 1.8f);

    if (!hasAnalysis || analysis.source < 0) {
        textAt(window, fontReg, 10, "Select a device on the map to run BFS blast",
               COL_FAINT, ix + 20.f, iy + 74.f, 'l', 0.9f);
        textAt(window, fontReg, 10, "radius, Dijkstra cheapest-path and DFS reach.",
               COL_FAINT, ix + 20.f, iy + 92.f, 'l', 0.9f);
        return;
    }

    const DeviceInfo& dev = graph->node(analysis.source);
    float pop = easeOutBack(clampf(analysisAnim, 0.f, 1.f));

    // title row: name + status badge + CRIT chip
    textAt(window, fontDispMed, 17, dev.name, COL_TXT, ix + 20.f, iy + 42.f - (1.f - pop) * 6.f, 'l');
    float nx = ix + 20.f + textW(fontDispMed, 17, dev.name) + 12.f;
    float scw = chip(window, fontMed, nx, iy + 45.f, statusName(dev.status),
                     mix(statusColor(dev.status), COL_TXT, 0.25f),
                     withA(statusColor(dev.status), 26), withA(statusColor(dev.status), 100), 8.f, 7.f);
    if (dev.critical)
        chip(window, fontMed, nx + scw + 8.f, iy + 45.f, "CRIT",
             COL_PATH, withA(COL_PATH, 26), withA(COL_PATH, 110), 8.f, 7.f);

    // leader rows
    char v1[24], v2[28], v3[12];
    std::snprintf(v1, sizeof(v1), "%d NODES", analysis.reachCount);
    std::snprintf(v2, sizeof(v2), "%d / %d HOPS", analysis.pathCost, analysis.pathLen > 0 ? analysis.pathLen - 1 : 0);
    std::snprintf(v3, sizeof(v3), "%s", analysis.criticalReachable ? "YES" : "NO");

    float right = ix + iw - 20.f;
    leaderRow(window, fontReg, ix + 20.f, right, iy + 82.f,
              "BLAST RADIUS", "BFS", v1,
              analysisIncident ? COL_INF : COL_ACC);
    leaderRow(window, fontReg, ix + 20.f, right, iy + 106.f,
              "PATH COST", "DIJKSTRA", v2, COL_PATH);
    leaderRow(window, fontReg, ix + 20.f, right, iy + 130.f,
              "CRITICAL REACHABLE", "", v3,
              analysis.criticalReachable ? COL_SUSP : COL_SAFE);

    // reach bar (animated + shimmer)
    float frac = (graph->nodeCount() > 1)
                 ? static_cast<float>(analysis.reachCount) / (graph->nodeCount() - 1) : 0.f;
    float target = clampf(frac, 0.f, 1.f);
    float shown = easeOutCubic(clampf(analysisAnim * 1.4f, 0.f, 1.f)) * target;
    rrect(window, sf::FloatRect({ix + 20.f, iy + ih - 22.f}, {iw - 40.f, 3.f}), 1.5f, COL_LINE);
    if (shown > 0.01f) {
        sf::Color barCol = analysisIncident ? COL_INF : COL_ACC;
        rrect(window, sf::FloatRect({ix + 20.f, iy + ih - 22.f}, {(iw - 40.f) * shown, 3.f}),
              1.5f, barCol);
        float sx = ix + 20.f + std::fmod(animTime * 120.f, (iw - 40.f) * shown + 60.f) - 30.f;
        rrect(window, sf::FloatRect({sx, iy + ih - 22.f}, {22.f, 3.f}), 1.5f,
              withA(COL_TXT, 70));
    }
}

void Gui::drawFooter(sf::RenderWindow& window) {
    thickLine(window, {24.f, 764.5f}, {LOGICAL_W - 24.f, 764.5f}, 1.f, COL_LINE);

    // live status counters (numbers roll toward the real values)
    struct SDef { float x; sf::Color c; const char* label; };
    const SDef sdef[4] = {
        {36.f,  COL_SAFE, "SAFE"},
        {148.f, COL_SUSP, "SUSPICIOUS"},
        {272.f, COL_INF,  "INFECTED"},
        {396.f, COL_QUAR, "QUARANTINED"},
    };
    for (int i = 0; i < 4; i++) {
        int val = static_cast<int>(statRoll[i] + 0.5f);
        sf::Color nc = (i == 2 && val > 0) ? COL_INF : COL_TXT;
        char n[8];
        std::snprintf(n, sizeof(n), "%d", val);
        textAt(window, fontDisp, 26, n, nc, sdef[i].x, 784.f, 'l');
        sf::CircleShape d(3.2f);
        d.setPosition({sdef[i].x + 1.f, 828.f});
        d.setFillColor(sdef[i].c);
        window.draw(d);
        textMid(window, fontReg, 8, sdef[i].label, COL_FAINT, sdef[i].x + 12.f, 831.f, 'l', 1.6f);
    }

    // capture progress + shimmer
    textAt(window, fontReg, 8, "CAPTURE", COL_FAINT, 520.f, 786.f, 'l', 2.2f);
    char cap[32];
    std::snprintf(cap, sizeof(cap), "%d / %d", stats.logsDone, stats.logsTotal);
    textAt(window, fontMed, 12, cap, COL_TXT, 520.f, 800.f, 'l', 1.f);
    float bw = 150.f;
    rrect(window, sf::FloatRect({520.f, 824.f}, {bw, 2.5f}), 1.25f, COL_LINE);
    float fill = clampf(statRoll[4], 0.f, 1.f);
    if (fill > 0.01f) {
        rrect(window, sf::FloatRect({520.f, 824.f}, {bw * fill, 2.5f}), 1.25f, COL_ACC);
        float sx = 520.f + std::fmod(animTime * 110.f, bw * fill + 50.f) - 25.f;
        rrect(window, sf::FloatRect({sx, 824.f}, {18.f, 2.5f}), 1.25f, withA(COL_TXT, 80));
    }

    // blacklist size (small, honest data)
    char bl[32];
    std::snprintf(bl, sizeof(bl), "BLACKLIST %d", stats.blacklistCount);
    textAt(window, fontReg, 8, bl, COL_FAINT, 700.f, 786.f, 'l', 1.8f);
    textAt(window, fontReg, 8, "4 RULES ACTIVE", COL_FAINT, 700.f, 802.f, 'l', 1.8f);

    // buttons with real anatomy
    for (int i = 0; i < 4; i++) {
        GuiButton& b = buttons[i];
        if (b.action == 0)
            std::snprintf(b.label, sizeof(b.label), "%s", stats.paused ? "RESUME" : "PAUSE");
        b.enabled = (b.action != 2) || (selectedNode >= 0);
        if (b.action == 3) b.enabled = stats.undoAvailable;

        sf::FloatRect r = b.rect;
        sf::Color fill, border, labelCol;
        const char* key = "";
        switch (b.action) {
            case 0: key = "SPC"; break;
            case 2: key = "Q";   break;
            case 3: key = "U";   break;
            default: key = "R";  break;
        }
        if (b.action == 4) {
            // primary button (light fill)
            fill = b.hover ? COL_TXT : mix(COL_TXT, COL_PANEL, 0.06f);
            border = COL_TXT;
            labelCol = COL_INK;
        } else if (!b.enabled) {
            fill = COL_PANEL;
            border = COL_LINE;
            labelCol = COL_FAINT;
        } else if (b.hover) {
            fill = COL_PANEL2;
            border = mix(COL_LINE2, COL_TXT, 0.18f);
            labelCol = COL_TXT;
        } else {
            fill = COL_PANEL2;
            border = COL_LINE;
            labelCol = mix(COL_TXT, COL_PANEL, 0.12f);
        }
        rrect(window, r, 8.f, fill, border, 1.f);
        if (b.hover && b.enabled) {
            // top-edge highlight on hover (lit border)
            thickLine(window, {r.position.x + 8.f, r.position.y + 1.f},
                      {r.position.x + r.size.x - 8.f, r.position.y + 1.f},
                      1.f, withA(COL_TXT, 46));
        }

        // label + kbd chip, both centered as a group
        float tw = textW(fontMed, 11, b.label, 1.1f);
        float kw = textW(fontReg, 8, key, 1.f) + 12.f;
        float total = tw + 8.f + kw;
        float lx = r.position.x + (r.size.x - total) * 0.5f;
        float midY = r.position.y + r.size.y * 0.5f;
        textMid(window, fontMed, 11, b.label, labelCol, lx, midY, 'l', 1.1f);
        sf::Color kbg = (b.action == 4) ? withA(COL_INK, 30) : COL_PANEL;
        sf::Color kbd = (b.action == 4) ? withA(COL_INK, 60) : COL_LINE2;
        sf::Color kfg = (b.action == 4) ? mix(COL_INK, COL_TXT, 0.35f)
                       : (b.enabled ? COL_DIM : COL_FAINT);
        chip(window, fontReg, lx + tw + 8.f, midY - 9.5f, key, kfg, kbg, kbd, 8.f, 6.f);
    }

    textAt(window, fontReg, 8, "1-4 speed    Q quarantine    U undo    R report    ESC quit",
           COL_FAINT, 1564.f, 862.f, 'r', 1.4f);
}

void Gui::drawToasts(sf::RenderWindow& window) {
    if (toastCount == 0) return;
    const float mx = mapRect.position.x;
    float baseY = mapRect.position.y + mapRect.size.y - 66.f;

    for (int i = 0; i < toastCount; i++) {
        const GuiToast& t = toasts[i];
        if (t.text[0] == '\0') continue;
        float t01 = clampf(t.age / 0.5f, 0.f, 1.f);
        float slide = 26.f * (1.f - easeOutCubic(t01));
        float fade = (t.age > 5.4f) ? clampf((6.f - t.age) / 0.6f, 0.f, 1.f) : 1.f;
        unsigned a = static_cast<unsigned>(255.f * fade * smooth01(t01));

        float w = textW(fontMed, 10.5, t.text, 1.02f) + 46.f;
        float y = baseY - (toastCount - 1 - i) * 42.f;
        float x = mx + 22.f - slide;

        rrect(window, sf::FloatRect({x, y}, {w, 32.f}), 8.f,
              sf::Color(21, 21, 26, static_cast<std::uint8_t>(235 * fade)),
              withA(COL_LINE2, static_cast<unsigned>(220 * fade)), 1.f);
        rrect(window, sf::FloatRect({x + 6.f, y + 8.f}, {3.f, 16.f}), 1.5f,
              withA(COL_ACC, a));
        textMid(window, fontMed, 10.5, t.text, withA(COL_TXT, a), x + 20.f, y + 16.f, 'l', 1.02f);
    }
}

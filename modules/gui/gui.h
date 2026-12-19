// gui.h - CyberGuard console GUI (SFML 3.0). Owner: M4
//
// The GUI is a *view* of the engine plus a small command queue:
//   - main.cpp feeds it engine state (alerts, analysis, counters)
//   - the GUI feeds main.cpp back GuiCommands (select / quarantine / undo / pause)
// The GUI never touches the detector or the trees - it only reads the Graph.
//
// Visual style (v2 "console"): neutral charcoal canvas, hairline panels,
// one restrained electric-blue accent + amber for the Dijkstra path, real
// button anatomy, film grain and vignette, and a full set of live motion
// effects (flowing link dots, animated dashes, breathing blast rings,
// slide-in alerts, number rolls, boot sequence). The GUI is the only place
// where any of this lives; the engine stays pure logic.
#pragma once
#include <SFML/Graphics.hpp>
#include <optional>
#include "common.h"
#include "ds/graph.h"

// Counters main passes to the GUI once per frame.
struct GuiStats {
    float simTime;        // simulated seconds since capture start
    bool  paused;         // is the log stream paused?
    bool  streaming;      // are there still log entries waiting?
    int   speedIndex;     // 0 = 1x, 1 = 2x, 2 = 4x, 3 = 8x
    int   logsDone;       // log entries processed so far
    int   logsTotal;      // log entries in the capture
    int   alertCount;     // alerts raised so far
    int   blacklistCount; // keys in the blacklist tree
    bool  undoAvailable;  // quarantine stack is not empty
};

// One clickable button (labels and hit boxes are set up in Gui::init).
struct GuiButton {
    sf::FloatRect rect;
    char label[24];
    int  action;          // 0 pause, 2 quarantine, 3 undo, 4 report
    bool enabled;
    bool hover;
};

// A short-lived banner message (slide-in, bottom of the map panel).
struct GuiToast {
    char  text[112];
    float age;            // seconds since it was shown
};

// A ripple that expands and fades at a click point.
struct GuiRipple {
    float x, y;
    float age;
    sf::Color color;
};

class Gui {
public:
    // Loads the fonts and computes the node layout for the network.
    // Returns false if no font could be loaded (the app then exits).
    bool init(const Graph* network);

    // ---- engine -> GUI (called by main) ----
    void pushAlert(const Alert& a);                    // newest alert into the feed
    void setPriority(const Alert* top, int n);         // MinHeap top threats (1..3)
    void setAnalysis(const AttackAnalysis& a, bool incident);
    void clearAnalysis();
    void toast(const char* msg);
    void setStats(const GuiStats& s);

    // ---- user input ----
    // Mouse events only; main.cpp keeps the keyboard shortcuts.
    void handleEvent(const sf::Event& e, const sf::RenderWindow& window);

    // ---- GUI -> engine ----
    bool pollCommand(GuiCommand& out);                 // queued clicks
    bool consumeReportRequest();                       // "SAVE REPORT" button
    int  speedIndex() const { return stats.speedIndex; }
    void setSpeedIndex(int idx);                       // keys 1-4
    int  selection() const { return selectedNode; }    // current device selection

    // ---- frame ----
    void update(float dt);                             // animations / hovers
    void draw(sf::RenderWindow& window);               // everything

private:
    // fonts: Space Grotesk display face + JetBrains Mono data face
    // (each falls back to the other / system mono if a file is missing)
    sf::Font fontReg, fontMed, fontBold, fontDisp, fontDispMed;

    // read-only view of the engine
    const Graph* graph;

    // state
    GuiStats        stats;
    AttackAnalysis  analysis;
    bool            hasAnalysis;
    bool            analysisIncident;
    float           analysisAnim;                      // badge / bar pop-in
    Alert           feed[RECENT_ALERTS];
    float           feedAnim[RECENT_ALERTS];           // slide-in per row (age)
    int             feedCount;
    Alert           priorityTop[3];
    int             priorityCount;
    GuiButton       buttons[4];
    sf::FloatRect   speedCell[4];
    float           speedThumb;                        // animated segment index
    int             hoveredNode;
    int             selectedNode;
    sf::Vector2f    nodePos[MAX_NODES];
    int             nodeDepth[MAX_NODES];              // BFS column (for hop badges)
    float           nodePulse[MAX_NODES];              // click/alert ripple per node
    sf::Color       nodePulseCol[MAX_NODES];
    float           feedFlash;                         // red edge pulse on crit alert
    float           shakeTime;                         // micro screen shake
    float           shakeX, shakeY;
    float           animTime;                          // master clock
    float           bootTime;                          // intro splash timer (0 = done)
    float           bootFade;                          // boot fade-out 1 -> 0
    float           statRoll[8];                       // eased display values (counters, capture)
    float           toastY[3];
    GuiRipple       ripples[12];
    int             rippleCount;
    GuiToast        toasts[3];
    int             toastCount;
    GuiCommand      cmdQueue[8];
    int             cmdHead;
    int             cmdCount;
    bool            reportRequest;
    sf::Vector2f    mousePos;
    sf::Vector2f    mouseParallax;

    // fixed layout (logical canvas 1600 x 900)
    sf::FloatRect   mapRect, feedRect, inspectRect;
    sf::FloatRect   feedRow[RECENT_ALERTS];

    // prebuilt ambience
    sf::VertexArray lift;                              // central canvas lift
    sf::VertexArray vignette;                          // darkened edges
    sf::Texture     grainTex;
    std::optional<sf::Sprite> grain;   // SFML 3 Sprite has no default ctor

    // helpers
    void computeLayout();
    void handleClick();
    void pushCommand(int type, int node);
    void selectNode(int node);
    void spawnRipple(float x, float y, sf::Color c);
    void drawAmbience(sf::RenderWindow& window);
    void drawBoot(sf::RenderWindow& window);
    void drawHeader(sf::RenderWindow& window);
    void drawMap(sf::RenderWindow& window);
    void drawFeed(sf::RenderWindow& window);
    void drawInspector(sf::RenderWindow& window);
    void drawFooter(sf::RenderWindow& window);
    void drawToasts(sf::RenderWindow& window);
};

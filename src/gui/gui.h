// gui.h - CyberGuard console GUI (SFML 3.0). Owner: M4
//
// The GUI is a *view* of the engine plus a small command queue:
//   - main.cpp feeds it engine state (alerts, analysis, counters)
//   - the GUI feeds main.cpp back GuiCommands (select / quarantine / undo / pause)
// The GUI never touches the detector or the trees - it only reads the Graph.
//
// Visual style: deep-space navy background with drifting stars, glowing
// outlined type, particle bursts, screen shake and flash on alerts,
// banner toasts - the same "game cinema" feel as the team's SFML work.
#pragma once
#include <SFML/Graphics.hpp>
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
    int  action;          // 0 pause, 1 speed, 2 quarantine, 3 undo, 4 report
    bool enabled;
    bool hover;
};

// A short-lived banner message (scale-in, bottom of the map).
struct GuiToast {
    char  text[112];
    float age;            // seconds since it was shown
};

// Background stars / drifting motes.
struct GuiStar {
    float x, y;
    float speed;
    float size;
    float phase;          // twinkle offset
};

// Particle for alert bursts (position, velocity, colour, life 0..1).
struct GuiParticle {
    float x, y;
    float vx, vy;
    float life;
    sf::Color color;
};

// A bright packet travelling along one network link.
struct GuiPacket {
    int from, to;
    float t;              // 0..1 along the link
    float speed;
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
    void setSpeedIndex(int idx);                       // keys 1..4
    int  selection() const { return selectedNode; }    // current device selection

    // ---- frame ----
    void update(float dt);                             // animations / hovers
    void draw(sf::RenderWindow& window);               // everything

private:
    // fonts (bundled JetBrains Mono with a Windows fallback)
    sf::Font fontReg, fontMed, fontBold;

    // read-only view of the engine
    const Graph* graph;

    // state
    GuiStats        stats;
    AttackAnalysis  analysis;
    bool            hasAnalysis;
    bool            analysisIncident;
    Alert           feed[RECENT_ALERTS];
    int             feedCount;
    Alert           priorityTop[3];
    int             priorityCount;
    GuiButton       buttons[5];
    int             hoveredNode;
    int             selectedNode;
    sf::Vector2f    nodePos[MAX_NODES];
    sf::Color       nodeFlashColor[MAX_NODES];
    float           nodeFlash[MAX_NODES];
    float           feedAnim[RECENT_ALERTS];           // slide-in per row
    float           animTime;                          // master clock
    float           bgPulse;                           // glow pulse phase
    float           titleFloat;                        // title wobble phase
    float           bootTime;                          // intro splash timer
    float           screenFlash;                       // white flash 0..1
    float           shakeTime;                         // screen shake timer
    float           shakeX, shakeY;                    // current shake offset
    GuiStar         stars[90];
    GuiParticle     particles[160];
    int             particleCount;
    GuiPacket       packets[28];
    int             packetCount;
    float           packetTimer;
    GuiToast        toasts[3];
    int             toastCount;
    GuiCommand      cmdQueue[8];
    int             cmdHead;
    int             cmdCount;
    bool            reportRequest;
    sf::Vector2f    mousePos;
    bool            mouseInside;

    // fixed layout (logical canvas 1600 x 900)
    sf::FloatRect   mapRect, alertRect, inspectRect, footerRect;
    sf::FloatRect   feedRow[RECENT_ALERTS];

    // helpers
    void computeLayout();
    void handleClick();
    void pushCommand(int type, int node);
    void selectNode(int node);
    void spawnBurst(sf::Vector2f at, sf::Color color, int count);
    void drawBackground(sf::RenderWindow& window);
    void drawBoot(sf::RenderWindow& window);
    void drawHeader(sf::RenderWindow& window);
    void drawMap(sf::RenderWindow& window);
    void drawAlertPanel(sf::RenderWindow& window);
    void drawInspector(sf::RenderWindow& window);
    void drawFooter(sf::RenderWindow& window);
    void drawToasts(sf::RenderWindow& window);
};

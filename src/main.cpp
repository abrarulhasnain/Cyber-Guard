// main.cpp - CyberGuard entry point. Owner: M4
//
// Wires the modules together:
//   io/         -> loads data/network.txt, data/blacklist.txt, data/logs.txt
//   detection/  -> Detector scores every log entry and raises alerts
//   analysis/   -> blast radius (BFS), cheapest path (Dijkstra), reachability (DFS)
//   ds/         -> all engine state lives in the team data structures
//   gui/        -> SFML 3.0 console; sends GuiCommands back to this loop
//
// The main loop is the only place where engine state changes:
// the GUI never touches the detector or the trees.
#include <SFML/Graphics.hpp>

#include <optional>

#include "common.h"
#include "ds/graph.h"
#include "ds/avl.h"
#include "ds/bst.h"
#include "ds/queue.h"
#include "ds/stack.h"
#include "ds/minheap.h"
#include "detection/detector.h"
#include "analysis/analysis.h"
#include "io/log_loader.h"
#include "io/network_loader.h"
#include "io/report_writer.h"
#include "gui/gui.h"

// Logical canvas size (the window letterboxes this on resize).
const float LOGICAL_W = 1600.f;
const float LOGICAL_H = 900.f;

// ALERT_* as readable text (same names the report writer uses). Time: O(1)
static const char* alertTypeName(int type) {
    switch (type) {
        case ALERT_BLACKLIST: return "BLACKLIST";
        case ALERT_SUBNET:    return "SUBNET";
        case ALERT_PORTSCAN:  return "PORTSCAN";
        case ALERT_FLOOD:     return "FLOOD";
        default:              return "UNKNOWN";
    }
}

// Playback speeds for the log stream (keys 1-4 / SPEED button).
const float SPEEDS[4] = {1.f, 2.f, 4.f, 8.f};

// Read-only impact assessment for an operator-selected device.
// Same computation as analyzeAttack, but WITHOUT changing any device status -
// merely inspecting a device must not mark it infected.
// Time: O(V * (V + E))
static AttackAnalysis inspectNode(const Graph& g, int node) {
    AttackAnalysis res;
    res.source = -1;
    res.reachCount = 0;
    res.criticalReachable = false;
    res.criticalNode = -1;
    res.pathLen = 0;
    res.pathCost = 0;
    for (int i = 0; i < MAX_NODES; i++) {
        res.reach[i] = 0;
        res.hops[i] = 0;
        res.path[i] = 0;
    }
    if (node < 0 || node >= g.nodeCount()) return res;

    res.source = node;
    bfsReach(g, node, res);                 // blast radius
    dijkstraToCritical(g, node, res);       // cheapest path to the critical asset

    // can ANY critical device still be reached? (iterative DFS per critical)
    int tempPath[MAX_NODES];
    int tempLen = 0;
    for (int i = 0; i < g.nodeCount(); i++) {
        if (g.node(i).critical && dfsFindPath(g, node, i, tempPath, tempLen)) {
            res.criticalReachable = true;
            break;
        }
    }
    return res;
}

// Fits the 1600x900 canvas into the window as a letterbox.
// Guards against 0x0 (minimized) windows. Time: O(1)
static void fitView(sf::RenderWindow& window) {
    sf::Vector2u size = window.getSize();
    if (size.x == 0 || size.y == 0) return;

    float scale = (static_cast<float>(size.x) / LOGICAL_W < static_cast<float>(size.y) / LOGICAL_H)
                  ? static_cast<float>(size.x) / LOGICAL_W
                  : static_cast<float>(size.y) / LOGICAL_H;
    float vpW = LOGICAL_W * scale / static_cast<float>(size.x);
    float vpH = LOGICAL_H * scale / static_cast<float>(size.y);

    sf::View view(sf::FloatRect({0.f, 0.f}, {LOGICAL_W, LOGICAL_H}));
    view.setViewport(sf::FloatRect({(1.f - vpW) * 0.5f, (1.f - vpH) * 0.5f}, {vpW, vpH}));
    window.setView(view);
}

int main() {
    // ---------------------------------------------------- load engine data
    Graph graph;
    AVLTree<DeviceInfo> devices;
    if (!loadNetwork("data/network.txt", graph, devices)) {
        printf("CyberGuard: cannot read data/network.txt\n");
        return 1;
    }
    BST blacklist;
    if (!loadBlacklist("data/blacklist.txt", blacklist)) {
        printf("CyberGuard: cannot read data/blacklist.txt\n");
        return 1;
    }
    Queue<LogEntry> logs;
    if (!loadLogs("data/logs.txt", logs)) {
        printf("CyberGuard: cannot read data/logs.txt\n");
        return 1;
    }
    const int logsTotal = logs.size();

    AVLTree<IPRecord> records;                 // per-source-IP counters (detector)
    Detector detector(blacklist, records, devices);
    AVLTree<Alert> history;                    // full alert history, sorted by time
    MinHeap<Alert> priority;                   // most urgent alert first
    Stack<UndoAction> undo;                    // quarantine undo stack

    // ------------------------------------------------------- window + GUI
    sf::RenderWindow window(sf::VideoMode({1600u, 900u}),
                            "CyberGuard - Network Defense Console",
                            sf::Style::Default);
    window.setFramerateLimit(60);
    fitView(window);

    Gui gui;
    if (!gui.init(&graph)) {
        printf("CyberGuard: cannot load fonts (assets/fonts/*.ttf)\n");
        return 1;
    }

    // ------------------------------------------------------------- state
    sf::Clock clock;
    float simTime = 0.f;                       // simulated capture time (seconds)
    bool paused = false;
    int alertId = 0;
    int logsDone = 0;
    LogEntry pending;                          // front entry of the queue (Queue has no peek)
    bool hasPending = false;
    bool endToastShown = false;                // "capture complete" toast fires once
    bool shownIsIncident = false;              // is the shown assessment a live incident?
    int shownSource = -1;                      // source of the shown assessment
    bool reportRequested = false;              // keyboard "R" -> save report

    // Re-runs the assessment that is currently on screen (after a status
    // change). Incidents re-run analyzeAttack, inspections stay read-only.
    // Time: O(V * (V + E))
    auto refreshShown = [&]() {
        if (shownSource < 0) return;
        AttackAnalysis res = shownIsIncident ? analyzeAttack(graph, shownSource)
                                             : inspectNode(graph, shownSource);
        gui.setAnalysis(res, shownIsIncident);
    };

    // Every state change goes through here, whether it came from a GUI
    // button (GuiCommand) or from a keyboard shortcut. Time: O(V + E)
    auto runCommand = [&](const GuiCommand& cmd) {
        switch (cmd.type) {
            case CMD_SELECT_NODE: {
                // operator inspection: read-only assessment
                AttackAnalysis res = inspectNode(graph, cmd.node);
                gui.setAnalysis(res, false);
                shownIsIncident = false;
                shownSource = cmd.node;
                break;
            }
            case CMD_QUARANTINE: {
                if (quarantineNode(graph, cmd.node, undo)) {
                    gui.toast("Device quarantined - links cut, undo available");
                    refreshShown();
                } else {
                    gui.toast("Cannot quarantine this device");
                }
                break;
            }
            case CMD_UNDO: {
                if (undoQuarantine(graph, undo)) {
                    gui.toast("Last quarantine reverted");
                    refreshShown();
                } else {
                    gui.toast("Nothing to undo");
                }
                break;
            }
            case CMD_TOGGLE_PAUSE:
                paused = !paused;
                break;
            default:
                break;
        }
    };

    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;              // clamp after window drags / stalls

        // ------------------------------------------------------- events
        while (const std::optional<sf::Event> ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                break;
            }
            else if (ev->is<sf::Event::Resized>()) {
                fitView(window);
            }
            else if (const auto* key = ev->getIf<sf::Event::KeyPressed>()) {
                GuiCommand cmd;
                switch (key->code) {
                    case sf::Keyboard::Key::Escape: window.close(); break;
                    case sf::Keyboard::Key::Space:  cmd.type = CMD_TOGGLE_PAUSE; cmd.node = 0; runCommand(cmd); break;
                    case sf::Keyboard::Key::Q:
                        if (gui.selection() >= 0) {
                            cmd.type = CMD_QUARANTINE;
                            cmd.node = gui.selection();
                            runCommand(cmd);
                        }
                        break;
                    case sf::Keyboard::Key::U:      cmd.type = CMD_UNDO; cmd.node = 0; runCommand(cmd); break;
                    case sf::Keyboard::Key::R:      reportRequested = true; break;
                    case sf::Keyboard::Key::Num1:   gui.setSpeedIndex(0); break;
                    case sf::Keyboard::Key::Num2:   gui.setSpeedIndex(1); break;
                    case sf::Keyboard::Key::Num3:   gui.setSpeedIndex(2); break;
                    case sf::Keyboard::Key::Num4:   gui.setSpeedIndex(3); break;
                    default: break;
                }
            }
            else {
                gui.handleEvent(*ev, window);
            }
        }
        if (!window.isOpen()) break;

        // --------------------------------------------------- sim clock
        if (!paused && (hasPending || !logs.isEmpty()))
            simTime += dt * SPEEDS[gui.speedIndex()];

        // -------- feed the detector with every log entry that is "due"
        int guard = 0;
        while (!paused && guard < 40) {
            guard++;
            if (!hasPending) {
                if (logs.isEmpty()) break;
                pending = logs.dequeue();
                hasPending = true;
            }
            if (static_cast<float>(pending.time) > simTime) break;
            hasPending = false;
            logsDone++;

            Alert alert;
            if (detector.process(pending, alert)) {
                alertId++;
                alert.id = alertId;
                history.insert(historyKey(alert.time, alert.id), alert);
                priority.insert(alert);
                gui.pushAlert(alert);

                // top-3 of the priority MinHeap for the threat strip
                Alert top[3];
                int topCount = 0;
                while (topCount < 3 && !priority.isEmpty())
                    top[topCount++] = priority.extractMin();
                for (int i = 0; i < topCount; i++) priority.insert(top[i]);
                gui.setPriority(top, topCount);

                // incident response: automatic impact analysis on the target
                char msg[112];
                if (alert.targetNode >= 0) {
                    AttackAnalysis res = analyzeAttack(graph, alert.targetNode);
                    gui.setAnalysis(res, true);
                    shownIsIncident = true;
                    shownSource = alert.targetNode;
                    sprintf(msg, "ALERT #%d %s - %d nodes at risk from %s",
                            alert.id, alertTypeName(alert.type),
                            res.reachCount, graph.node(alert.targetNode).name);
                } else {
                    sprintf(msg, "ALERT #%d %s - target outside the known devices",
                            alert.id, alertTypeName(alert.type));
                }
                gui.toast(msg);
            }
        }

        // one-shot notice when the capture is fully played out
        if (!endToastShown && logsDone >= logsTotal && !hasPending && logs.isEmpty()) {
            endToastShown = true;
            char msg[112];
            sprintf(msg, "Capture complete - %d entries processed, %d alerts raised",
                    logsDone, alertId);
            gui.toast(msg);
        }

        // ------------------------------------------- GUI commands
        GuiCommand cmd;
        while (gui.pollCommand(cmd)) runCommand(cmd);

        // ------------------------------------------------- report button
        if (reportRequested || gui.consumeReportRequest()) {
            reportRequested = false;
            if (writeAlertsReport("data/report.txt", history))
                gui.toast("Report saved to data/report.txt");
            else
                gui.toast("Could not write data/report.txt");
        }

        // -------------------------------------------------- stats + frame
        GuiStats st;
        st.simTime = simTime;
        st.paused = paused;
        st.streaming = hasPending || !logs.isEmpty();
        st.speedIndex = gui.speedIndex();
        st.logsDone = logsDone;
        st.logsTotal = logsTotal;
        st.alertCount = alertId;
        st.blacklistCount = blacklist.size();
        st.undoAvailable = !undo.isEmpty();
        gui.setStats(st);

        gui.update(dt);
        gui.draw(window);
        window.display();
    }

    // never lose the alerts: the report is written on exit too
    if (alertId > 0) writeAlertsReport("data/report.txt", history);
    return 0;
}

// test_m3.cpp - tests for LinkedList, Graph, analysis and network loader. Owner: M3
#include <cstdio>
#include <cstring>
#include "common.h"
#include "ds/graph.h"
#include "ds/avl.h"
#include "analysis/analysis.h"
#include "io/network_loader.h"

static int failures = 0;

// Prints PASS or FAIL for one check
static void check(bool ok, const char* name) {
    if (ok) printf("PASS: %s\n", name);
    else { printf("FAIL: %s\n", name); failures++; }
}

// Makes a DeviceInfo from name, ip text and critical flag
static DeviceInfo makeDevice(const char* name, const char* ip, bool critical) {
    DeviceInfo d;
    d.id = 0;
    snprintf(d.name, MAX_NAME, "%s", name);
    d.ip = ipFromString(ip);
    d.critical = critical;
    d.status = STATUS_SAFE;
    return d;
}

// Builds the example network by hand (same as data/network.txt)
static void buildExample(Graph& g) {
    g.addNode(makeDevice("Internet",  "45.33.12.1",    false));   // 0
    g.addNode(makeDevice("Firewall",  "192.168.1.1",   false));   // 1
    g.addNode(makeDevice("Router",    "192.168.1.2",   false));   // 2
    g.addNode(makeDevice("WebServer", "192.168.1.10",  false));   // 3
    g.addNode(makeDevice("DBServer",  "192.168.1.20",  true));    // 4
    g.addNode(makeDevice("PC-A",      "192.168.1.101", false));   // 5
    g.addNode(makeDevice("PC-B",      "192.168.1.102", false));   // 6
    g.addNode(makeDevice("PC-C",      "192.168.1.103", false));   // 7
    g.addEdge(0, 1, 2);
    g.addEdge(1, 2, 1);
    g.addEdge(2, 3, 2);
    g.addEdge(2, 5, 3);
    g.addEdge(2, 6, 3);
    g.addEdge(3, 4, 4);
    g.addEdge(6, 7, 2);
}

// Returns the BFS hop count of 'node' inside a result, or -1 if not reached
static int hopsOf(const AttackAnalysis& a, int node) {
    for (int i = 0; i < a.reachCount; i++)
        if (a.reach[i] == node) return a.hops[i];
    return -1;
}

static void testGraphBasics() {
    printf("--- Graph basics ---\n");
    Graph g;
    buildExample(g);
    check(g.nodeCount() == 8 && g.edgeCount() == 7, "8 nodes and 7 edges");
    check(g.neighbors(2).size() == 4, "router has 4 neighbours");
    check(!g.addEdge(0, 99, 1), "reject bad node id in addEdge");
    check(!g.addEdge(2, 2, 1), "reject self loop");
    check(!g.addEdge(0, 1, 1), "reject duplicate edge");
    check(!g.addEdge(0, 5, 0), "reject weight 0");
    g.setStatus(99, STATUS_INFECTED);                  // must not crash
    check(g.getStatus(99) == -1, "getStatus bad id = -1");
    check(g.node(99).id == -1, "node(bad id) returns dummy with id -1");
    check(g.neighbors(99).size() == 0, "neighbors(bad id) is empty");
}

static void testBfsDijkstraDfs() {
    printf("--- BFS / Dijkstra / DFS ---\n");
    Graph g;
    buildExample(g);
    AttackAnalysis a;

    bfsReach(g, 3, a);
    printf("BFS from WebServer (blast radius):\n");
    for (int i = 0; i < a.reachCount; i++)
        printf("   %s  (%d hops)\n", g.node(a.reach[i]).name, a.hops[i]);
    check(a.reachCount == 7, "BFS from 3 reaches 7 other nodes");
    check(hopsOf(a, 4) == 1 && hopsOf(a, 2) == 1, "DBServer and Router are 1 hop from WebServer");
    check(hopsOf(a, 0) == 3 && hopsOf(a, 7) == 3, "Internet and PC-C are 3 hops from WebServer");

    dijkstraToCritical(g, 0, a);
    printf("Cheapest path Internet -> DBServer (cost %d):  ", a.pathCost);
    for (int i = 0; i < a.pathLen; i++) printf("%s%s", g.node(a.path[i]).name, i + 1 < a.pathLen ? " -> " : "\n");
    check(a.criticalNode == 4 && a.pathCost == 9 && a.pathLen == 5, "Dijkstra from 0: DBServer, cost 9, 5 nodes");
    check(a.path[0] == 0 && a.path[1] == 1 && a.path[2] == 2 && a.path[3] == 3 && a.path[4] == 4, "Dijkstra path is 0-1-2-3-4");

    dijkstraToCritical(g, 3, a);
    check(a.criticalNode == 4 && a.pathCost == 4 && a.pathLen == 2, "Dijkstra from WebServer: cost 4");

    int path[MAX_NODES];
    int len;
    check(dfsFindPath(g, 0, 4, path, len) && len == 5 && path[0] == 0 && path[len - 1] == 4, "DFS finds path 0 -> 4");
    check(dfsFindPath(g, 5, 5, path, len) && len == 1, "DFS from a node to itself");
}

static void testQuarantineUndo() {
    printf("--- Quarantine and undo ---\n");
    Graph g;
    buildExample(g);
    Stack<UndoAction> undo;
    AttackAnalysis a;
    int path[MAX_NODES];
    int len;

    check(quarantineNode(g, 3, undo), "quarantine WebServer");
    check(g.getStatus(3) == STATUS_QUARANTINED, "status is QUARANTINED");
    check(!quarantineNode(g, 3, undo), "cannot quarantine twice");
    check(!quarantineNode(g, 99, undo), "quarantine bad id fails");

    check(!dfsFindPath(g, 0, 4, path, len), "DBServer unreachable from Internet (DFS)");
    dijkstraToCritical(g, 0, a);
    check(a.criticalNode == -1, "Dijkstra finds no critical device");
    bfsReach(g, 0, a);
    check(a.reachCount == 5 && hopsOf(a, 3) == -1 && hopsOf(a, 4) == -1, "BFS from 0 reaches only 5 nodes");

    check(undoQuarantine(g, undo), "undo quarantine");
    check(g.getStatus(3) == STATUS_SAFE, "status restored to SAFE");
    check(dfsFindPath(g, 0, 4, path, len), "DBServer reachable again after undo");
    check(!undoQuarantine(g, undo), "undo on empty stack returns false");
}

static void testAnalyzeAttack() {
    printf("--- analyzeAttack ---\n");
    Graph g;
    buildExample(g);
    AttackAnalysis r = analyzeAttack(g, 3);
    check(r.source == 3 && r.reachCount == 7, "source 3, blast radius 7");
    check(r.criticalReachable && r.criticalNode == 4 && r.pathCost == 4, "critical DBServer reachable, cost 4");
    check(g.getStatus(3) == STATUS_INFECTED, "target is INFECTED");
    check(g.getStatus(0) == STATUS_SUSPICIOUS && g.getStatus(4) == STATUS_SUSPICIOUS, "reachable nodes are SUSPICIOUS");

    Graph g2;
    buildExample(g2);
    Stack<UndoAction> undo;
    quarantineNode(g2, 5, undo);
    AttackAnalysis r2 = analyzeAttack(g2, 3);
    check(g2.getStatus(5) == STATUS_QUARANTINED, "quarantined node stays quarantined");
    check(r2.reachCount == 6 && hopsOf(r2, 5) == -1, "quarantined node is not in blast radius");

    AttackAnalysis r3 = analyzeAttack(g2, 99);
    check(r3.source == -1 && r3.reachCount == 0, "analyzeAttack with bad id is safe");
}

static void testLoader() {
    printf("--- loadNetwork ---\n");
    Graph g;
    AVLTree<DeviceInfo> devs;
    check(loadNetwork("data/network.txt", g, devs), "network.txt loads");
    check(g.nodeCount() == 8 && g.edgeCount() == 7, "loaded 8 nodes and 7 edges");
    check(devs.size() == 8, "8 devices in AVL tree");
    DeviceInfo* d = devs.find((long long)ipFromString("192.168.1.20"));
    check(d != nullptr && d->id == 4 && d->critical && strcmp(d->name, "DBServer") == 0, "AVL find by IP gives DBServer");
    check(strcmp(g.node(3).name, "WebServer") == 0, "node 3 is WebServer");

    Graph g2;
    AVLTree<DeviceInfo> devs2;
    check(!loadNetwork("nofile.txt", g2, devs2), "missing file returns false");
}

int main() {
    testGraphBasics();
    testBfsDijkstraDfs();
    testQuarantineUndo();
    testAnalyzeAttack();
    testLoader();
    printf("\n%s (%d failures)\n", failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED", failures);
    return failures;
}
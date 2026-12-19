// analysis.cpp - BFS, DFS, Dijkstra, quarantine/undo. Owner: M3
#include "analysis/analysis.h"
#include "ds/queue.h"
#include "ds/minheap.h"

// Item stored in the min-heap for Dijkstra: "node can be reached with cost dist"
struct HeapItem {
    int node;
    int dist;
};

// MinHeap needs this: smaller distance = higher priority
inline bool operator<(const HeapItem& a, const HeapItem& b) {
    return a.dist < b.dist;
}

// ---------------------------------------------------------------------
// BFS (Queue): visits nodes level by level, so hops = shortest hop count.
// Time: O(V + E)
void bfsReach(const Graph& g, int start, AttackAnalysis& out) {
    out.reachCount = 0;
    if (start < 0 || start >= g.nodeCount()) return;
    if (g.getStatus(start) == STATUS_QUARANTINED) return;

    bool visited[MAX_NODES];
    int  dist[MAX_NODES];
    for (int i = 0; i < MAX_NODES; i++) { visited[i] = false; dist[i] = 0; }

    Queue<int> q;
    visited[start] = true;
    q.enqueue(start);

    while (!q.isEmpty()) {
        int u = q.dequeue();
        // walk through all neighbours of u
        for (const LinkedList<Edge>::Node* p = g.neighbors(u).head(); p != nullptr; p = p->next) {
            int v = p->data.to;
            if (visited[v]) continue;
            if (g.getStatus(v) == STATUS_QUARANTINED) continue;   // blocked node

            visited[v] = true;
            dist[v] = dist[u] + 1;
            out.reach[out.reachCount] = v;
            out.hops[out.reachCount] = dist[v];
            out.reachCount++;
            q.enqueue(v);
        }
    }
}

// ---------------------------------------------------------------------
// Iterative DFS (Stack): goes deep first. parent[] remembers how we reached
// each node so the path can be rebuilt. Time: O(V + E)
bool dfsFindPath(const Graph& g, int from, int to, int path[], int& len) {
    len = 0;
    if (from < 0 || from >= g.nodeCount()) return false;
    if (to < 0 || to >= g.nodeCount()) return false;
    if (g.getStatus(from) == STATUS_QUARANTINED) return false;
    if (g.getStatus(to) == STATUS_QUARANTINED) return false;

    bool visited[MAX_NODES];
    int  parent[MAX_NODES];
    for (int i = 0; i < MAX_NODES; i++) { visited[i] = false; parent[i] = -1; }

    Stack<int> s;
    visited[from] = true;
    s.push(from);

    bool found = false;
    while (!s.isEmpty()) {
        int u = s.pop();
        if (u == to) { found = true; break; }
        for (const LinkedList<Edge>::Node* p = g.neighbors(u).head(); p != nullptr; p = p->next) {
            int v = p->data.to;
            if (visited[v]) continue;
            if (g.getStatus(v) == STATUS_QUARANTINED) continue;
            visited[v] = true;
            parent[v] = u;
            s.push(v);
        }
    }
    if (!found) return false;

    // walk back from 'to' to 'from' (gives the path in reverse order)
    int temp[MAX_NODES];
    int count = 0;
    int cur = to;
    while (cur != -1) {
        temp[count] = cur;
        count++;
        cur = parent[cur];
    }
    // reverse it into path[]
    for (int i = 0; i < count; i++) path[i] = temp[count - 1 - i];
    len = count;
    return true;
}

// ---------------------------------------------------------------------
// Dijkstra (Min-Heap): always expands the cheapest unfinished node.
// The first critical node taken out of the heap is the nearest one.
// Time: O((V + E) log V)
void dijkstraToCritical(const Graph& g, int start, AttackAnalysis& out) {
    out.criticalNode = -1;
    out.pathLen = 0;
    out.pathCost = 0;
    if (start < 0 || start >= g.nodeCount()) return;
    if (g.getStatus(start) == STATUS_QUARANTINED) return;

    const int INF = 1000000000;
    int  dist[MAX_NODES];
    int  prev[MAX_NODES];
    bool done[MAX_NODES];
    for (int i = 0; i < MAX_NODES; i++) { dist[i] = INF; prev[i] = -1; done[i] = false; }

    // an item is pushed at most once per edge direction, so this is big enough
    MinHeap<HeapItem> heap(MAX_NODES * MAX_NODES);
    dist[start] = 0;
    HeapItem first;
    first.node = start;
    first.dist = 0;
    heap.insert(first);

    int found = -1;
    while (!heap.isEmpty()) {
        HeapItem item = heap.extractMin();
        int u = item.node;
        if (done[u]) continue;            // old, more expensive entry: skip it
        done[u] = true;

        if (g.node(u).critical) { found = u; break; }

        for (const LinkedList<Edge>::Node* p = g.neighbors(u).head(); p != nullptr; p = p->next) {
            int v = p->data.to;
            if (done[v]) continue;
            if (g.getStatus(v) == STATUS_QUARANTINED) continue;
            int newDist = dist[u] + p->data.weight;
            if (newDist < dist[v]) {      // found a cheaper way to v
                dist[v] = newDist;
                prev[v] = u;
                HeapItem next;
                next.node = v;
                next.dist = newDist;
                heap.insert(next);
            }
        }
    }
    if (found == -1) return;              // no critical device reachable

    // rebuild path using prev[] (reverse order first)
    int temp[MAX_NODES];
    int count = 0;
    int cur = found;
    while (cur != -1) {
        temp[count] = cur;
        count++;
        cur = prev[cur];
    }
    for (int i = 0; i < count; i++) out.path[i] = temp[count - 1 - i];
    out.pathLen = count;
    out.pathCost = dist[found];
    out.criticalNode = found;
}

// ---------------------------------------------------------------------
// Full analysis of an attacked node. Time: O(V * (V + E)) because DFS runs
// once per critical device (V and E are small here).
AttackAnalysis analyzeAttack(Graph& g, int node) {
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
    bfsReach(g, node, res);                // blast radius
    dijkstraToCritical(g, node, res);      // cheapest path to nearest critical

    // DFS check: can ANY critical device still be reached?
    int tempPath[MAX_NODES];
    int tempLen = 0;
    for (int i = 0; i < g.nodeCount(); i++) {
        if (g.node(i).critical && dfsFindPath(g, node, i, tempPath, tempLen)) {
            res.criticalReachable = true;
            break;
        }
    }

    // update statuses (quarantined nodes stay quarantined)
    if (g.getStatus(node) != STATUS_QUARANTINED)
        g.setStatus(node, STATUS_INFECTED);
    for (int i = 0; i < res.reachCount; i++) {
        int id = res.reach[i];
        if (g.getStatus(id) == STATUS_SAFE)
            g.setStatus(id, STATUS_SUSPICIOUS);
    }
    return res;
}

// ---------------------------------------------------------------------
// Quarantine: remember the old status on the stack, then block the node.
// Returns false for a bad id or an already quarantined node. Time: O(1)
bool quarantineNode(Graph& g, int node, Stack<UndoAction>& undo) {
    if (node < 0 || node >= g.nodeCount()) return false;
    if (g.getStatus(node) == STATUS_QUARANTINED) return false;

    UndoAction a;
    a.node = node;
    a.prevStatus = g.getStatus(node);
    undo.push(a);
    g.setStatus(node, STATUS_QUARANTINED);
    return true;
}

// Undo: pop the last action and restore the old status.
// Returns false if there is nothing to undo. Time: O(1)
bool undoQuarantine(Graph& g, Stack<UndoAction>& undo) {
    if (undo.isEmpty()) return false;
    UndoAction a = undo.pop();
    g.setStatus(a.node, a.prevStatus);
    return true;
}
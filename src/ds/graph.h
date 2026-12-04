// graph.h - Undirected weighted graph (adjacency list). Owner: M3
// Node status is stored inside DeviceInfo.status.
#pragma once
#include "common.h"
#include "ds/linkedlist.h"

struct Edge { int to; int weight; };

class Graph {
private:
    DeviceInfo nodes[MAX_NODES];          // node data, index = node id
    LinkedList<Edge> adj[MAX_NODES];      // adj[i] = list of edges leaving node i
    int n;                                // number of nodes
    int e;                                // number of (undirected) edges
    DeviceInfo invalidNode;               // returned by node() for a bad id
    LinkedList<Edge> emptyList;           // returned by neighbors() for a bad id

    // true if id is a real node id. Time: O(1)
    bool validId(int id) const { return id >= 0 && id < n; }

    // true if edge a-b already exists. Time: O(degree of a)
    bool hasEdge(int a, int b) const {
        for (const LinkedList<Edge>::Node* p = adj[a].head(); p != nullptr; p = p->next) {
            if (p->data.to == b) return true;
        }
        return false;
    }

public:
    Graph() : n(0), e(0) {
        invalidNode.id = -1;
        invalidNode.name[0] = '\0';
        invalidNode.ip = 0;
        invalidNode.critical = false;
        invalidNode.status = STATUS_SAFE;
    }

    // Adds a device and returns its id (0,1,2... in insertion order).
    // Returns -1 if the graph is full (MAX_NODES). Time: O(1)
    int addNode(const DeviceInfo& d) {
        if (n >= MAX_NODES) return -1;
        int id = n;
        nodes[id] = d;
        nodes[id].id = id;                // id always matches the position
        n++;
        return id;
    }

    // Adds an undirected edge a-b. Returns false for bad ids, a self loop,
    // weight <= 0 or an edge that already exists. Time: O(degree)
    bool addEdge(int a, int b, int weight) {
        if (!validId(a) || !validId(b)) return false;
        if (a == b) return false;
        if (weight <= 0) return false;
        if (hasEdge(a, b)) return false;

        Edge ab; ab.to = b; ab.weight = weight;
        Edge ba; ba.to = a; ba.weight = weight;
        adj[a].pushBack(ab);              // undirected = store in both lists
        adj[b].pushBack(ba);
        e++;
        return true;
    }

    int nodeCount() const { return n; }   // O(1)
    int edgeCount() const { return e; }   // O(1)

    // Device info of a node. For a bad id returns a dummy node with id = -1.
    // Time: O(1)
    const DeviceInfo& node(int id) const {
        if (!validId(id)) return invalidNode;
        return nodes[id];
    }

    // Sets the status of a node. Bad id or bad status is ignored. Time: O(1)
    void setStatus(int id, int status) {
        if (!validId(id)) return;
        if (status < STATUS_SAFE || status > STATUS_QUARANTINED) return;
        nodes[id].status = status;
    }

    // Status of a node, or -1 for a bad id. Time: O(1)
    int getStatus(int id) const {
        if (!validId(id)) return -1;
        return nodes[id].status;
    }

    // List of edges leaving this node (empty list for a bad id). Time: O(1)
    const LinkedList<Edge>& neighbors(int id) const {
        if (!validId(id)) return emptyList;
        return adj[id];
    }
};
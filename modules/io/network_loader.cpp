// network_loader.cpp - network.txt reader. Owner: M3
#include "io/network_loader.h"
#include <cstdio>

// Reads the next line that is not blank and not a '#' comment into buf.
// Returns false at end of file. Time: O(length of skipped lines)
static bool nextLine(FILE* f, char* buf, int size) {
    while (fgets(buf, size, f) != nullptr) {
        const char* p = buf;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\r' || *p == '\0') continue;
        return true;
    }
    return false;
}

// Does the real reading. Returns false on the first problem found.
// Time: O((N + E) log N)
static bool readNetwork(FILE* f, Graph& g, AVLTree<DeviceInfo>& devices) {
    char line[256];
    int nodeCount, edgeCount;

    // first line: "nodeCount edgeCount"
    if (!nextLine(f, line, sizeof(line))) return false;
    if (sscanf(line, "%d %d", &nodeCount, &edgeCount) != 2) return false;
    if (nodeCount < 0 || nodeCount > MAX_NODES || edgeCount < 0) return false;

    // device lines: "id name ip critical"
    for (int i = 0; i < nodeCount; i++) {
        if (!nextLine(f, line, sizeof(line))) return false;

        int id, crit;
        char ipText[32];
        DeviceInfo d;
        if (sscanf(line, "%d %31s %31s %d", &id, d.name, ipText, &crit) != 4) return false;
        if (id != i) return false;                 // ids must be 0,1,2... in order

        d.id = id;
        d.ip = ipFromString(ipText);
        d.critical = (crit != 0);
        d.status = STATUS_SAFE;

        int newId = g.addNode(d);
        if (newId < 0) return false;
        // store the graph's copy of the device in the AVL tree, key = IP
        if (!devices.insert((long long)d.ip, g.node(newId))) return false;  // duplicate IP
    }

    // edge lines: "a b weight"
    for (int i = 0; i < edgeCount; i++) {
        if (!nextLine(f, line, sizeof(line))) return false;
        int a, b, w;
        if (sscanf(line, "%d %d %d", &a, &b, &w) != 3) return false;
        if (!g.addEdge(a, b, w)) return false;     // bad id / duplicate / bad weight
    }
    return true;
}

// Opens the file, fills the graph and the device tree. Returns false if the
// file is missing or its content is invalid.
bool loadNetwork(const char* path, Graph& g, AVLTree<DeviceInfo>& devices) {
    FILE* f = fopen(path, "r");
    if (f == nullptr) return false;
    bool ok = readNetwork(f, g, devices);
    fclose(f);
    return ok;
}
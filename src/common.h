// common.h - SHARED CONTRACT for all 4 members.
// Do NOT edit alone. Any change must be agreed by all 4 members.
#pragma once
#include <cstdio>

// ---------- Limits ----------
const int MAX_NODES = 50;
const int MAX_NAME  = 32;
const int MAX_PORTS = 64;     // distinct ports remembered per IP
const int RECENT_ALERTS = 8;  // alerts shown in GUI panel

// ---------- Detection thresholds (time is in seconds) ----------
const int WINDOW_SECS    = 5;
const int PORTSCAN_PORTS = 15;   // > this many distinct ports inside window
const int FLOOD_REQUESTS = 100;  // > this many requests inside window

typedef unsigned int IPv4;       // a.b.c.d packed into 32 bits

enum NodeStatus { STATUS_SAFE = 0, STATUS_SUSPICIOUS = 1, STATUS_INFECTED = 2, STATUS_QUARANTINED = 3 };
enum AlertType  { ALERT_BLACKLIST = 1, ALERT_SUBNET = 2, ALERT_PORTSCAN = 3, ALERT_FLOOD = 4 };
enum Severity   { SEV_CRITICAL = 1, SEV_HIGH = 2, SEV_MEDIUM = 3 };   // 1 = most urgent
enum GuiCmdType { CMD_NONE = 0, CMD_SELECT_NODE, CMD_QUARANTINE, CMD_UNDO, CMD_TOGGLE_PAUSE };

struct LogEntry   { int time; IPv4 srcIP; IPv4 dstIP; int dstPort; int bytes; };
struct Alert      { int id; int time; IPv4 srcIP; int targetNode; int type; int severity; };
struct DeviceInfo { int id; char name[MAX_NAME]; IPv4 ip; bool critical; int status; };
struct IPRecord   {
    IPv4 ip;
    int  windowStart;          // time of first request in current window
    int  requestCount;         // requests in current window
    int  portCount;            // distinct ports in current window
    int  ports[MAX_PORTS];
    int  alertedMask;          // bit (1<<alertType) set = already alerted, so no spam
};
struct UndoAction { int node; int prevStatus; };   // pushed on undo Stack at quarantine

// Result of analysing one attacked node (filled by analysis module, read by GUI)
struct AttackAnalysis {
    int  source;                     // attacked node id (-1 = none)
    int  reachCount;                 // nodes reachable (BFS), excluding quarantined
    int  reach[MAX_NODES];           // their ids
    int  hops[MAX_NODES];            // BFS distance of reach[i] from source
    bool criticalReachable;          // can a critical device still be reached?
    int  criticalNode;               // nearest critical device (-1 = none)
    int  pathLen;                    // cheapest path (Dijkstra) source -> criticalNode
    int  path[MAX_NODES];
    int  pathCost;
};

struct GuiCommand { int type; int node; };        // GUI -> main

// Alert priority: lower severity number first, older first on ties (used by MinHeap<Alert>)
inline bool operator<(const Alert& a, const Alert& b) {
    if (a.severity != b.severity) return a.severity < b.severity;
    return a.time < b.time;
}

// ---------- IP helpers ----------
inline IPv4 ipFromString(const char* s) {
    unsigned a = 0, b = 0, c = 0, d = 0;
    sscanf(s, "%u.%u.%u.%u", &a, &b, &c, &d);
    return (a << 24) | (b << 16) | (c << 8) | d;
}
inline void ipToString(IPv4 ip, char* out) {      // out must hold >= 16 chars
    sprintf(out, "%u.%u.%u.%u", (ip >> 24) & 255, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
}
// ---------- Keys for trees ----------
inline long long blacklistKeyExact(IPv4 ip)  { return (long long)ip; }                              // single IP
inline long long blacklistKeySubnet(IPv4 ip) { return (1LL << 32) | (long long)(ip & 0xFFFFFF00u); } // whole /24
inline long long historyKey(int time, int id){ return (long long)time * 100000LL + id; }            // alert history (sorted by time)
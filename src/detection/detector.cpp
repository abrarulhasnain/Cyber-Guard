// detector.cpp - implementation of Detector. Owner: M2
#include "detection/detector.h"

// Stores references to the three shared trees. Time: O(1)
Detector::Detector(BST& bl, AVLTree<IPRecord>& rec, AVLTree<DeviceInfo>& dev)
    : blacklist(bl), records(rec), devices(dev) {
}

// Finds the counter record of this source IP; creates a fresh one if the IP
// is new. Time: O(log n) where n = number of different source IPs seen
IPRecord* Detector::getRecord(IPv4 ip) {
    IPRecord* r = records.find((long long)ip);
    if (r != nullptr) return r;

    IPRecord fresh;
    fresh.ip = ip;
    fresh.windowStart = 0;
    fresh.requestCount = 0;
    fresh.portCount = 0;
    for (int i = 0; i < MAX_PORTS; i++) fresh.ports[i] = 0;
    fresh.alertedMask = 0;
    records.insert((long long)ip, fresh);
    return records.find((long long)ip);
}

// Updates the request counter and distinct-port list of this IP.
// If the time window is over, the counters start again from zero.
// Time: O(MAX_PORTS) = O(1) because MAX_PORTS is a constant
void Detector::updateRecord(IPRecord* r, const LogEntry& e) {
    // first request ever, or the old window has expired -> start a new window
    if (r->requestCount == 0 || e.time - r->windowStart >= WINDOW_SECS) {
        r->windowStart = e.time;
        r->requestCount = 0;
        r->portCount = 0;
    }
    r->requestCount++;

    // remember this port only if we have not seen it in this window
    bool seen = false;
    for (int i = 0; i < r->portCount; i++) {
        if (r->ports[i] == e.dstPort) { seen = true; break; }
    }
    if (!seen && r->portCount < MAX_PORTS) {
        r->ports[r->portCount] = e.dstPort;
        r->portCount++;
    }
}

// Raises an alert of this type, but only if this IP was not alerted for this
// type before (checked with alertedMask). Fills 'out'. Time: O(log n)
// because it looks up the target device in the AVL tree.
bool Detector::raise(IPRecord* r, int type, int severity, const LogEntry& e, Alert& out) {
    int bit = 1 << type;
    if ((r->alertedMask & bit) != 0) return false;   // already alerted, no spam
    r->alertedMask = r->alertedMask | bit;

    out.id = 0;                                      // main will set the real id
    out.time = e.time;
    out.srcIP = e.srcIP;
    out.type = type;
    out.severity = severity;

    DeviceInfo* d = devices.find((long long)e.dstIP);
    if (d != nullptr) out.targetNode = d->id;
    else              out.targetNode = -1;
    return true;
}

// Checks one log entry against all 4 rules in this order:
// blacklist, subnet, port scan, flood. Returns true if a NEW alert was raised.
// Time: O(log n) per log
bool Detector::process(const LogEntry& e, Alert& out) {
    IPRecord* r = getRecord(e.srcIP);
    updateRecord(r, e);

    // Rule 1: exact IP is blacklisted -> CRITICAL
    if (blacklist.contains(blacklistKeyExact(e.srcIP)) &&
        raise(r, ALERT_BLACKLIST, SEV_CRITICAL, e, out)) return true;

    // Rule 2: the /24 subnet is blacklisted -> HIGH
    if (blacklist.contains(blacklistKeySubnet(e.srcIP)) &&
        raise(r, ALERT_SUBNET, SEV_HIGH, e, out)) return true;

    // Rule 3: too many different ports inside the window -> HIGH
    if (r->portCount > PORTSCAN_PORTS &&
        raise(r, ALERT_PORTSCAN, SEV_HIGH, e, out)) return true;

    // Rule 4: too many requests inside the window -> MEDIUM
    if (r->requestCount > FLOOD_REQUESTS &&
        raise(r, ALERT_FLOOD, SEV_MEDIUM, e, out)) return true;

    return false;
}
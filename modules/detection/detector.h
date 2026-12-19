// detector.h - Detects suspicious traffic from a stream of log entries.
// Owner: M2
#pragma once
#include "common.h"
#include "ds/bst.h"
#include "ds/avl.h"

class Detector {
private:
    BST& blacklist;                    // blacklisted IPs and /24 subnets
    AVLTree<IPRecord>& records;        // per-source-IP counters
    AVLTree<DeviceInfo>& devices;      // key = device IP

    IPRecord* getRecord(IPv4 ip);
    void updateRecord(IPRecord* r, const LogEntry& e);
    bool raise(IPRecord* r, int type, int severity, const LogEntry& e, Alert& out);

public:
    Detector(BST& blacklist, AVLTree<IPRecord>& records, AVLTree<DeviceInfo>& devices);
    bool process(const LogEntry& e, Alert& out);
};
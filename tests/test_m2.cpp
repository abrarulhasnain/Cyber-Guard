// test_m2.cpp - standalone tests for BST, AVLTree and Detector. Owner: M2
#include <cstdio>
#include "common.h"
#include "ds/bst.h"
#include "ds/avl.h"
#include "detection/detector.h"

static int failures = 0;

// Prints PASS or FAIL for one check
static void check(bool ok, const char* name) {
    if (ok) printf("PASS: %s\n", name);
    else { printf("FAIL: %s\n", name); failures++; }
}

static void testBST() {
    BST b;
    check(b.insert(50), "bst insert 50");
    check(b.insert(30), "bst insert 30");
    check(b.insert(70), "bst insert 70");
    check(!b.insert(50), "bst rejects duplicate");
    check(b.contains(30) && !b.contains(99), "bst contains");
    check(b.size() == 3, "bst size");
    check(b.height() == 2, "bst height");
}

static void testAVL() {
    AVLTree<int> t;
    for (int i = 1; i <= 1000; i++) t.insert(i, i * 10);   // sorted input = worst case for BST
    check(t.size() == 1000, "avl size 1000");
    check(t.height() <= 14, "avl stays balanced (height <= 14)");
    check(!t.insert(5, 0), "avl rejects duplicate");
    int* p = t.find(500);
    check(p != nullptr && *p == 5000, "avl find 500");
    check(t.find(5000) == nullptr, "avl find missing = nullptr");
    int out[20];
    int n = t.rangeQuery(10, 14, out, 20);
    check(n == 5 && out[0] == 100 && out[4] == 140, "avl rangeQuery 10..14");
    n = t.rangeQuery(10, 100, out, 3);
    check(n == 3, "avl rangeQuery respects maxOut");
}

static void testDetector() {
    BST bl;
    AVLTree<IPRecord> recs;
    AVLTree<DeviceInfo> devs;

    DeviceInfo d;
    d.id = 3;
    d.ip = ipFromString("192.168.1.10");
    d.critical = true;
    d.status = STATUS_SAFE;
    snprintf(d.name, MAX_NAME, "Server");
    devs.insert((long long)d.ip, d);

    bl.insert(blacklistKeyExact(ipFromString("45.33.12.7")));
    bl.insert(blacklistKeySubnet(ipFromString("185.220.101.0")));
    Detector det(bl, recs, devs);

    Alert a;
    LogEntry e;
    e.dstIP = d.ip; e.dstPort = 80; e.bytes = 100;

    // blacklisted IP
    e.time = 1; e.srcIP = ipFromString("45.33.12.7");
    check(det.process(e, a) && a.type == ALERT_BLACKLIST && a.severity == SEV_CRITICAL
          && a.targetNode == 3 && a.id == 0, "blacklist alert");
    e.time = 2;
    check(!det.process(e, a), "blacklist alert only once per IP");

    // subnet
    e.time = 3; e.srcIP = ipFromString("185.220.101.50");
    check(det.process(e, a) && a.type == ALERT_SUBNET && a.severity == SEV_HIGH, "subnet alert");

    // unknown destination -> targetNode -1
    e.time = 4; e.srcIP = ipFromString("185.220.101.51"); e.dstIP = ipFromString("1.1.1.1");
    check(det.process(e, a) && a.targetNode == -1, "unknown dst gives -1");

    // port scan: 15 ports must NOT alert, the 16th must
    e.dstIP = d.ip; e.srcIP = ipFromString("10.0.0.9"); e.time = 10;
    bool early = false;
    for (int p = 1; p <= 15; p++) { e.dstPort = p; if (det.process(e, a)) early = true; }
    check(!early, "no portscan alert up to 15 ports");
    e.dstPort = 16;
    check(det.process(e, a) && a.type == ALERT_PORTSCAN && a.severity == SEV_HIGH, "portscan alert at 16th port");

    // flood: 100 requests must NOT alert, the 101st must
    e.srcIP = ipFromString("10.0.0.8"); e.dstPort = 80; e.time = 20;
    early = false;
    for (int i = 1; i <= 100; i++) { if (det.process(e, a)) early = true; }
    check(!early, "no flood alert up to 100 requests");
    check(det.process(e, a) && a.type == ALERT_FLOOD && a.severity == SEV_MEDIUM, "flood alert at 101st request");

    // slow traffic: 1 request every 10 seconds never alerts
    e.srcIP = ipFromString("10.0.0.7");
    early = false;
    for (int i = 0; i < 50; i++) { e.time = 100 + i * 10; e.dstPort = i + 1; if (det.process(e, a)) early = true; }
    check(!early, "slow traffic is clean (window resets)");
}

int main() {
    testBST();
    testAVL();
    testDetector();
    printf("\n%s (%d failures)\n", failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED", failures);
    return failures;
}
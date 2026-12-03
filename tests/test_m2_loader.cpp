// test_m2_loader.cpp - tests loadLogs and loadBlacklist using temp files. Owner: M2
#include <cstdio>
#include "common.h"
#include "ds/bst.h"
#include "ds/queue.h"
#include "io/log_loader.h"

int main() {
    // write small temp files
    FILE* f = fopen("tests\\tmp_logs.txt", "w");
    fprintf(f, "# time src dst port bytes\n\n1 10.0.0.1 192.168.1.10 80 500\n2 10.0.0.2 192.168.1.11 443 900\nbad line\n");
    fclose(f);
    f = fopen("tests\\tmp_bl.txt", "w");
    fprintf(f, "# blacklist\n45.33.12.7\n185.220.101.0/24\n10.1.0.0/16\n");
    fclose(f);

    Queue<LogEntry> q;
    BST bl;
    bool ok1 = loadLogs("tests\\tmp_logs.txt", q);
    bool ok2 = loadBlacklist("tests\\tmp_bl.txt", bl);
    printf("%s: files opened\n", (ok1 && ok2) ? "PASS" : "FAIL");
    printf("%s: 2 valid log lines (got %d)\n", q.size() == 2 ? "PASS" : "FAIL", q.size());
    LogEntry e = q.dequeue();
    printf("%s: first log parsed\n", (e.time == 1 && e.dstPort == 80 && e.bytes == 500
           && e.srcIP == ipFromString("10.0.0.1")) ? "PASS" : "FAIL");
    printf("%s: exact IP in blacklist\n", bl.contains(blacklistKeyExact(ipFromString("45.33.12.7"))) ? "PASS" : "FAIL");
    printf("%s: /24 subnet in blacklist\n", bl.contains(blacklistKeySubnet(ipFromString("185.220.101.99"))) ? "PASS" : "FAIL");
    printf("%s: /16 ignored (only 2 entries)\n", bl.size() == 2 ? "PASS" : "FAIL");
    printf("%s: missing file returns false\n", !loadLogs("nofile.txt", q) ? "PASS" : "FAIL");
    return 0;
}
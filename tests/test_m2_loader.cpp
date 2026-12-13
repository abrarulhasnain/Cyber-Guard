// test_m2_loader.cpp - tests loadLogs and loadBlacklist using temp files. Owner: M2
#include <cstdio>
#include "common.h"
#include "ds/bst.h"
#include "ds/queue.h"
#include "io/log_loader.h"

static int failures = 0;

// Prints PASS or FAIL for one check
static void check(bool ok, const char* name) {
    if (ok) printf("PASS: %s\n", name);
    else { printf("FAIL: %s\n", name); failures++; }
}

int main() {
    // write small temp files (forward slashes work on Windows and Linux)
    FILE* f = fopen("tests/tmp_logs.txt", "w");
    fprintf(f, "# time src dst port bytes\n\n1 10.0.0.1 192.168.1.10 80 500\n2 10.0.0.2 192.168.1.11 443 900\nbad line\n");
    fclose(f);
    f = fopen("tests/tmp_bl.txt", "w");
    fprintf(f, "# blacklist\n45.33.12.7\n185.220.101.0/24\n10.1.0.0/16\n");
    fclose(f);

    Queue<LogEntry> q;
    BST bl;
    bool ok1 = loadLogs("tests/tmp_logs.txt", q);
    bool ok2 = loadBlacklist("tests/tmp_bl.txt", bl);
    check(ok1 && ok2, "files opened");
    check(q.size() == 2, "2 valid log lines");
    LogEntry e = q.dequeue();
    check(e.time == 1 && e.dstPort == 80 && e.bytes == 500
          && e.srcIP == ipFromString("10.0.0.1"), "first log parsed");
    check(bl.contains(blacklistKeyExact(ipFromString("45.33.12.7"))), "exact IP in blacklist");
    check(bl.contains(blacklistKeySubnet(ipFromString("185.220.101.99"))), "/24 subnet in blacklist");
    check(bl.size() == 2, "/16 ignored (only 2 entries)");
    check(!loadLogs("nofile.txt", q), "missing file returns false");

    // clean up the temp files
    remove("tests/tmp_logs.txt");
    remove("tests/tmp_bl.txt");

    printf("\n%s (%d failures)\n", failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED", failures);
    return failures;
}

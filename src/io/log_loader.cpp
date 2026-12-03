// log_loader.cpp - file readers for logs and blacklist. Owner: M2
#include "io/log_loader.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

// Returns a pointer to the first non-space character of s. Time: O(length)
static const char* skipSpaces(const char* s) {
    while (*s == ' ' || *s == '\t') s++;
    return s;
}

// Reads logs.txt (one line: time srcIP dstIP dstPort bytes) and enqueues each
// valid line in file order. Skips blank lines and lines starting with '#'.
// Returns false only if the file cannot be opened. Time: O(L), L = lines
bool loadLogs(const char* path, Queue<LogEntry>& q) {
    FILE* f = fopen(path, "r");
    if (f == nullptr) return false;

    char line[256];
    while (fgets(line, sizeof(line), f) != nullptr) {
        const char* p = skipSpaces(line);
        if (*p == '#' || *p == '\n' || *p == '\r' || *p == '\0') continue;

        int time, port, bytes;
        char src[32], dst[32];
        int got = sscanf(p, "%d %31s %31s %d %d", &time, src, dst, &port, &bytes);
        if (got != 5) continue;                 // bad line, skip it

        LogEntry e;
        e.time = time;
        e.srcIP = ipFromString(src);
        e.dstIP = ipFromString(dst);
        e.dstPort = port;
        e.bytes = bytes;
        q.enqueue(e);
    }
    fclose(f);
    return true;
}

// Reads blacklist.txt. "a.b.c.d" is inserted as an exact IP key and
// "a.b.c.0/24" as a subnet key. Other prefix lengths are ignored.
// Returns false only if the file cannot be opened. Time: O(B log B) average
bool loadBlacklist(const char* path, BST& bst) {
    FILE* f = fopen(path, "r");
    if (f == nullptr) return false;

    char line[256];
    while (fgets(line, sizeof(line), f) != nullptr) {
        char* p = (char*)skipSpaces(line);
        if (*p == '#' || *p == '\n' || *p == '\r' || *p == '\0') continue;

        char* slash = strchr(p, '/');
        if (slash != nullptr) {
            int prefix = atoi(slash + 1);
            *slash = '\0';                       // cut the string at '/'
            if (prefix == 24)
                bst.insert(blacklistKeySubnet(ipFromString(p)));
            // only /24 is supported, other prefixes are skipped
        } else {
            bst.insert(blacklistKeyExact(ipFromString(p)));
        }
    }
    fclose(f);
    return true;
}
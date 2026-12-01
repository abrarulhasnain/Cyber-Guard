#include "report_writer.h"
#include <cstdio>
#include <climits> // LLONG_MAX

// Turns ALERT_* constants into readable text names. Time: O(1).
static const char* alertTypeName(int type) {
    switch (type) {
        case ALERT_BLACKLIST: return "BLACKLIST";
        case ALERT_SUBNET:    return "SUBNET";
        case ALERT_PORTSCAN:  return "PORTSCAN";
        case ALERT_FLOOD:     return "FLOOD";
        default:              return "UNKNOWN";
    }
}

// Turns SEV_* constants into readable text names. Time: O(1).
static const char* severityName(int severity) {
    switch (severity) {
        case SEV_CRITICAL: return "CRITICAL";
        case SEV_HIGH:     return "HIGH";
        case SEV_MEDIUM:   return "MEDIUM";
        default:           return "UNKNOWN";
    }
}

// Writes all alerts from history into a text report at path (title, total, one line per alert).
// Returns true on success, false if fopen fails. Time: O(n) where n = history.size().
bool writeAlertsReport(const char* path, const AVLTree<Alert>& history) {
    FILE* file = fopen(path, "w");
    if (file == nullptr) {
        return false;
    }

    int n = history.size();
    int alloc = (n == 0) ? 1 : n; // new Alert[0] is legal, but keep it simple and safe
    Alert* arr = new Alert[alloc];
    int written = history.rangeQuery(0, LLONG_MAX, arr, n); // all alerts, in time order

    fprintf(file, "========================================\n");
    fprintf(file, "        CYBERGUARD ALERT REPORT\n");
    fprintf(file, "========================================\n");
    fprintf(file, "Total alerts: %d\n\n", n);
    fprintf(file, "Id  Time   Source IP      Type       Severity   Target\n");
    fprintf(file, "----------------------------------------\n");

    for (int i = 0; i < written; i++) {
        char ipText[16];
        ipToString(arr[i].srcIP, ipText); // helper from common.h: dotted text like "10.0.0.1"

        const char* target;
        char targetBuf[16];
        if (arr[i].targetNode == -1) {
            target = "none";
        } else {
            sprintf(targetBuf, "%d", arr[i].targetNode);
            target = targetBuf;
        }

        fprintf(file, "%-4d %-6d %-15s %-10s %-10s %s\n",
            arr[i].id, arr[i].time, ipText,
            alertTypeName(arr[i].type),
            severityName(arr[i].severity),
            target);
    }

    fclose(file);
    delete[] arr;
    return true;
}

#pragma once
#include "common.h"
#include "../ds/avl.h"

// Writes all alerts from the AVL history tree into a readable text report.
// Returns true on success, false if the file cannot be opened.
// Time: O(n) where n = history.size()
bool writeAlertsReport(const char* path, const AVLTree<Alert>& history);

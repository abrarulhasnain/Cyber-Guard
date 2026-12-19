// log_loader.h - Reads logs.txt and blacklist.txt. Owner: M2
#pragma once
#include "common.h"
#include "ds/bst.h"
#include "ds/queue.h"

bool loadLogs(const char* path, Queue<LogEntry>& q);
bool loadBlacklist(const char* path, BST& bst);
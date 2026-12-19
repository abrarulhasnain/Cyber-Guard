// analysis.h - Attack analysis on the network graph. Owner: M3
#pragma once
#include "common.h"
#include "ds/graph.h"
#include "ds/stack.h"

// BFS from start: fills out.reachCount, out.reach[], out.hops[].
// 'start' itself is NOT included in reach[]. Quarantined nodes are skipped.
void bfsReach(const Graph& g, int start, AttackAnalysis& out);

// Iterative DFS: is 'to' reachable from 'from'? If yes, fills path[] and len.
bool dfsFindPath(const Graph& g, int from, int to, int path[], int& len);

// Dijkstra: cheapest path from start to the nearest critical device.
// Fills out.criticalNode (-1 if none), out.path[], out.pathLen, out.pathCost.
void dijkstraToCritical(const Graph& g, int start, AttackAnalysis& out);

// Runs BFS + Dijkstra + DFS for an attacked node and updates the statuses.
AttackAnalysis analyzeAttack(Graph& g, int node);

// Quarantine a node (remembers old status on the undo stack).
bool quarantineNode(Graph& g, int node, Stack<UndoAction>& undo);

// Undo the last quarantine.
bool undoQuarantine(Graph& g, Stack<UndoAction>& undo);
# CyberGuard — Project Documentation

## Overview

CyberGuard is a desktop network-defense console (C++ + SFML 3.0) that replays a
captured traffic log over a small company network, detects hostile traffic in
real time with four rules, and lets the operator quarantine devices. For every
alert it explains the blast radius and the cheapest path to the critical asset,
so containment is a decision, not a guess.

## Tech Stack

| Layer | Choice |
|---|---|
| Language | C++17 (compiled with MinGW `g++`) |
| GUI | SFML 3.0.0 (window, drawing, input) |
| Engine | Hand-written data structures and algorithms — no STL containers |
| Assets | JetBrains Mono + Space Grotesk (OFL) |
| Build | `build.ps1` (PowerShell + g++), `run.cmd` launcher |

## Key Features

- Four detection rules on every log entry: blacklisted IP, blacklisted /24
  subnet, port scan (>15 distinct ports in 5 s), flood (>100 requests in 5 s).
- Blast-radius analysis (BFS), cheapest path to the nearest critical device
  (Dijkstra), critical-reachability check (DFS).
- Quarantine a device (cuts its links) and undo one step at a time (undo stack).
- Alert report to `data/report.txt`, sorted by time (AVL range query).
- Live GUI: topology map, alert feed with priority threat queue, inspector,
  pause / 1x–8x playback / quarantine / undo / save-report controls.

## DSA Concepts Applied

| Concept | Structure | Use |
|---|---|---|
| Level-order traversal | Queue | BFS blast radius; spread stops at quarantined devices |
| Greedy relaxation | MinHeap | Dijkstra to the nearest critical asset, O((V+E) log V) |
| Recursive exploration | Stack | Iterative DFS + parent array for path reconstruction |
| Self-balancing BST | AVL | Alert history + per-IP counters; O(log n) worst case |
| Binary search tree | BST | Blacklist exact + /24 subnet lookup |
| Adjacency list | Graph + LinkedList | Neighbour scans in O(V + E) |
| LIFO reversal | Stack | Quarantine undo (`UndoAction{node, prevStatus}`) |

## How It Works (Flow Summary)

1. `main.cpp` loads `network.txt` (Graph + device table), `blacklist.txt` (BST),
   `logs.txt` (Queue of LogEntry).
2. A playback clock pops log entries at the selected speed and feeds each to the
   Detector (4 rules). A hit creates an Alert, stamped with a sequential id and
   stored in the AVL history under `time*100000 + id`.
3. CRITICAL alerts auto-focus the attacked device; `analyzeAttack` runs BFS +
   Dijkstra + DFS and the GUI marks blast-radius and path-to-critical.
4. The operator quarantines devices (Stack remembers what to undo), and the
   report is written on demand or at exit as one in-order walk of the history.

## Sample Output

![Console](screenshots/console.png)

`data/report.txt` for the bundled capture (7 alerts across all 4 rules):

```
========================================
        CYBERGUARD ALERT REPORT
========================================
Total alerts: 7

Id  Time   Source IP      Type       Severity   Target
----------------------------------------
1    50     45.33.12.7      BLACKLIST  CRITICAL   1
2    65     185.220.101.50  SUBNET     HIGH       5
3    67     185.220.101.51  SUBNET     HIGH       6
4    88     10.0.0.9        PORTSCAN   HIGH       2
5    105    91.214.6.77     BLACKLIST  CRITICAL   4
6    124    10.0.0.44       FLOOD      MEDIUM     3
7    163    10.0.0.77       PORTSCAN   HIGH       4
```

## Performance Notes

| Operation | Complexity | Where |
|---|---|---|
| Log lookup in window | O(1) amortized (rolling counters) | Detector |
| Blacklist lookup | O(log n) + O(log n) subnet walk | BST |
| Alert insert / history query | O(log n) insert, O(n) report walk | AVL |
| BFS blast radius | O(V + E) | Queue |
| Dijkstra to critical | O((V + E) log V) | MinHeap |
| DFS reachability | O(V + E) | Stack |
| Quarantine / undo | O(degree) / O(1) | Graph + Stack |

Memory: all structures are fixed arrays or linked nodes sized for the demo
network (`MAX_NODES = 50`), so there is no allocation in the alert path —
important because detection runs inside the frame loop.

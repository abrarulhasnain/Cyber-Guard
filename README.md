# CyberGuard — Network Defense Console

CyberGuard is a desktop network-security console written in C++ with an SFML 3.0 GUI.
It replays a captured traffic log over a small company network, detects hostile
traffic in real time, and helps the operator contain attacks by quarantining
devices — while showing exactly *why* each device matters (blast radius and the
cheapest path to the critical asset).

Every data structure from the ground up is hand written for this course:
no STL containers, no third-party engine code. The only external library is SFML
(window + drawing) and two bundled typefaces (JetBrains Mono + Space Grotesk, OFL licenses).

> **Repo layout:** this repository holds the C++/SFML project only.
> The course website lives in [raoqasim404/Vintage_](https://github.com/raoqasim404/Vintage_)
> and is deployed on Vercel.

---

## Features

| Area | What it does |
|---|---|
| Detection | 4 rules run on every log entry: **blacklisted IP**, **blacklisted /24 subnet**, **port scan** (>15 distinct ports in 5 s), **flood** (>100 requests in 5 s) |
| Analysis | **BFS** blast radius, **Dijkstra** cheapest path to the nearest critical device, **DFS** critical reachability |
| Response | Quarantine a device (cuts its links), undo the last quarantine (undo stack) |
| Reports | Text alert report written to `data/report.txt` (button, `R` key, or on exit) |
| GUI | Live topology map, alert feed with a priority threat queue, inspector, playback controls |

## Data Structures Used

| Structure | Where it lives | Why this one |
|---|---|---|
| Queue | detector → GUI pipeline | Strict FIFO of pending log entries; both sides make progress at their own rate |
| Stack | quarantine undo | Undos must replay in reverse order — LIFO is exactly right |
| MinHeap | Dijkstra frontier | Repeated extract-min over edge costs; a sorted list would make every pull O(n) |
| BST | blacklist store | Sorted insert and two lookups (exact IP, then subnet walk) without a hash map |
| AVL | alert history + per-IP counters | Timestamp-ordered inserts on a busy link stay O(log n) even in the worst case; the report is one range query over the same tree |
| Graph | network topology | BFS/DFS/Dijkstra all scan neighbour lists; adjacency lists make that O(V + E) |
| LinkedList | adjacency lists, quarantine list | Ordered traversal of neighbours and quarantine order, cheap push-front |

## DSA Concepts Applied

- **BFS (Queue)** — infection blast radius level by level; quarantined devices are
  walls, so the spread stops there.
- **Dijkstra (MinHeap + relaxation)** — cheapest weighted path from the attacked
  device to the nearest *critical* asset, so the operator knows what to protect first.
- **DFS (Stack)** — "can any critical device still be reached after quarantine?"
  (iterative, with a parent array for path reconstruction).
- **AVL rotations + in-order range query** — the alert timeline is one sorted tree;
  the report is `rangeQuery(0, LLONG_MAX)` over it.
- **BST insert/search** — blacklist membership, including the /24 subnet walk.
- **Undo (Stack of actions)** — quarantine is reversible one step at a time.

## Installation / How to Run

Requirements: **SFML 3.0.0** at `C:\SFML-3.0.0` (the official GCC/MinGW build),
`g++` (MinGW) and PowerShell.

```powershell
.\build.ps1
```

If your SFML lives somewhere else:

```powershell
.\build.ps1 -Sfml "D:\libs\SFML-3.0.0"
```

Then launch the app with the included runner (it adds the MSYS2 DLL directory
to `PATH` and runs from the repository root so `data/` and `assets/` resolve):

```powershell
.\run.cmd
```

## Input Format

Three text files in `data/` drive the simulation (`#` comment lines are ignored):

```
data/network.txt    nodeCount edgeCount        first data line
                    id name ip critical        one device per line
                    a b weight                 one link per line (risk 1..5)
data/blacklist.txt  a.b.c.d                    exact address
                    a.b.c.0/24                 whole subnet
data/logs.txt       time srcIP dstIP dstPort bytes   one capture row per line
```

The bundled `data/network.txt` (8 devices, 7 links, DBServer is critical):

```
8 7
0 Internet 45.33.12.1 0
1 Firewall 192.168.1.1 0
2 Router 192.168.1.2 0
3 WebServer 192.168.1.10 0
4 DBServer 192.168.1.20 1
5 PC-A 192.168.1.101 0
6 PC-B 192.168.1.102 0
7 PC-C 192.168.1.103 0
0 1 2
1 2 1
2 3 2
2 5 3
2 6 3
3 4 4
6 7 2
```

The bundled capture in `data/logs.txt` tells a story: quiet business traffic,
then a blacklisted host probes the firewall, a blacklisted subnet hits the PCs,
two port sweeps scan the router and the database server, and a flood buries the
web server — 7 alerts across all 4 rules. Focused rule-by-rule cases live in
`data/tests/`.

## Output Format

The console writes `data/report.txt`, sorted by time (then alert id):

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

## Controls

| Input | Action |
|---|---|
| Click a device | Inspect it (read-only impact assessment: blast radius, path to the critical asset) |
| Click an alert row | Focus the attacked device |
| `SPACE` / PAUSE button | Pause / resume the log stream |
| `1` `2` `3` `4` / SPEED button | Playback speed 1x / 2x / 4x / 8x |
| `Q` / QUARANTINE button | Quarantine the selected device |
| `U` / UNDO button | Undo the last quarantine |
| `R` / SAVE REPORT button | Write `data/report.txt` immediately |
| `ESC` | Quit (the report is saved automatically) |

## Code Highlights

Hand-written AVL rotation (`modules/ds/avl.h`) — the whole balance story is
four pointer moves and two height updates:

```cpp
Node* rotateRight(Node* y) {
    Node* x = y->left;
    Node* B = x->right;
    x->right = y;
    y->left = B;
    updateHeight(y);       // y is lower now, so update it first
    updateHeight(x);
    return x;
}
```

Dijkstra rides on our MinHeap — the heap item is just a node and a cost
(`modules/analysis/analysis.cpp`):

```cpp
struct HeapItem {
    int node;
    int dist;
};
inline bool operator<(const HeapItem& a, const HeapItem& b) {
    return a.dist < b.dist;
}
```

`analyzeAttack` composes the three graph walks: BFS marks the blast radius,
Dijkstra finds the nearest critical asset, DFS answers "is anything critical
still reachable?" after a quarantine (`modules/analysis/analysis.cpp`).

## Tests

Four suites cover the data structures and every module (see `tests/tests.md`
for expected output):

```powershell
g++ -std=c++17 -Wall -Imodules tests\test_m1.cpp -o tests\test_m1.exe; .\tests\test_m1.exe
g++ -std=c++17 -Wall -Imodules tests\test_m2.cpp modules\detection\detector.cpp -o tests\test_m2.exe; .\tests\test_m2.exe
g++ -std=c++17 -Wall -Imodules tests\test_m2_loader.cpp modules\io\log_loader.cpp -o tests\test_m2_loader.exe; .\tests\test_m2_loader.exe
g++ -std=c++17 -Wall -Imodules tests\test_m3.cpp modules\analysis\analysis.cpp modules\io\network_loader.cpp -o tests\test_m3.exe; .\tests\test_m3.exe
```

## Project layout

```
src/main.cpp          the main loop: wires every module together (the only place state changes)
modules/common.h      shared contract (structs, thresholds, IP helpers)
modules/ds/           hand-written Queue, Stack, MinHeap, BST, AVL, Graph, LinkedList
modules/detection/    Detector: the 4 rules over a stream of LogEntry
modules/analysis/     BFS / DFS / Dijkstra, quarantine + undo
modules/io/           loaders (network, logs, blacklist) + report writer
modules/gui/          SFML 3.0 console GUI (view + command queue)
data/                 input files (network, logs, blacklist) + focused test cases
tests/                unit tests for the data structures and each module
docs/                 project documentation + viva notes + screenshots
assets/fonts/         JetBrains Mono (OFL, see LICENSE-JetBrainsMono.txt)
build.ps1             Windows build script
run.cmd               Windows launcher (sets DLL path, keeps data/ resolving)
```

## Team

| Member | Milestone | What we built |
|---|---|---|
| Rao Qasim | M4 | SFML console GUI, main loop, integration |
| Abrar Ul Hasnain | M1 | MinHeap, Stack, Queue + first test suite, report writer |
| Manahil Noor | M2, M3 | BST, AVL, Detector; LinkedList, Graph |
| Faryal Eman | M2 | File loaders (logs, blacklist, network) |

## Future Improvements

- Read the capture from a live interface (pcap) instead of a replay file.
- Per-device ACLs — quarantine a single link instead of the whole device.
- Config file for the rule thresholds (15 ports / 100 requests / 5 s window).
- Sound or desktop notification on CRITICAL alerts.
- CSV export alongside the text report.

# CyberGuard test suites

Four standalone test programs — one per milestone. They do not need SFML:
every suite compiles with plain `g++` and the `modules/` headers.

Run them from the repository root (some suites read `data/network.txt`).

## How to build and run

```powershell
# M1 - core data structures (Queue, Stack, MinHeap)
g++ -std=c++17 -Wall -Imodules tests\test_m1.cpp -o tests\test_m1.exe
.\tests\test_m1.exe

# M2 - BST, AVLTree, Detector
g++ -std=c++17 -Wall -Imodules tests\test_m2.cpp modules\detection\detector.cpp -o tests\test_m2.exe
.\tests\test_m2.exe

# M2 - file loaders (loadLogs, loadBlacklist)
g++ -std=c++17 -Wall -Imodules tests\test_m2_loader.cpp modules\io\log_loader.cpp -o tests\test_m2_loader.exe
.\tests\test_m2_loader.exe

# M3 - Graph, BFS/DFS/Dijkstra, quarantine/undo, network loader
g++ -std=c++17 -Wall -Imodules tests\test_m3.cpp modules\analysis\analysis.cpp modules\io\network_loader.cpp -o tests\test_m3.exe
.\tests\test_m3.exe
```

Every suite prints `PASS`/`FAIL` per check and exits with the number of
failures (0 = success), so the exit code is the summary.

## What each suite covers

### test_m1.cpp (M1) — 43 checks
* `Queue`: FIFO order, size, empty safety (dequeue on empty returns `T()`)
* `Stack`: LIFO order, top, empty safety
* `MinHeap`: heap order, peek, extractMin, full-capacity rejection
* `MinHeap<Alert>`: severity first, earlier time on ties (the alert ordering)

### test_m2.cpp (M2)
* `BST`: insert, duplicate rejection, contains, size, height
* `AVLTree`: 1000 sorted inserts stay balanced (height ≤ 14), find, rangeQuery
* `Detector`: all four rules at their exact thresholds
  (blacklist, subnet, port scan at the 16th distinct port, flood at the 101st
  request), one alert per rule per IP (`alertedMask`), window reset on slow
  traffic, unknown destination -> `targetNode = -1`

### test_m2_loader.cpp (M2)
* `loadLogs`: skips comments/blanks/bad lines, parses all five fields
* `loadBlacklist`: exact IPs and /24 subnets stored, other prefixes ignored,
  missing file returns false

### test_m3.cpp (M3)
* `Graph`: node/edge insertion, rejection of bad ids, self loops, duplicates,
  weight <= 0; safe behaviour on invalid ids
* BFS blast radius hop counts on the example network
* Dijkstra: cheapest path Internet -> DBServer (cost 9, 5 nodes)
* DFS path reconstruction
* quarantine/undo: containment is visible to all three searches, undo restores
* `analyzeAttack`: status propagation (INFECTED/SUSPICIOUS), quarantined nodes
  stay quarantined
* `loadNetwork`: loads `data/network.txt` into graph + AVL device directory

## Demo data cross-check

`data/logs.txt` (218 entries) is designed to trigger exactly **7 alerts**
covering all four rules against `data/network.txt`:

| t | source | rule | severity | target |
|---|---|---|---|---|
| 50 | 45.33.12.7 | BLACKLIST | CRITICAL | Firewall |
| 65 | 185.220.101.50 | SUBNET | HIGH | PC-A |
| 67 | 185.220.101.51 | SUBNET | HIGH | PC-B |
| 88 | 10.0.0.9 | PORTSCAN | HIGH | Router |
| 105 | 91.214.6.77 | BLACKLIST | CRITICAL | DBServer |
| 124 | 10.0.0.44 | FLOOD | MEDIUM | WebServer |
| 163 | 10.0.0.77 | PORTSCAN | HIGH | DBServer |

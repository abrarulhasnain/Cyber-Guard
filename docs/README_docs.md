# CyberGuard — Viva Preparation Notes

This document explains the whole project from the ground up: what every module
does, why each data structure was chosen, and how to demo the app live.
Read it top to bottom once, then use the Q&A section for revision.

---

## 1. The one-minute story

> CyberGuard is a network defense console. It reads three files — a network
> topology, a blacklist, and a traffic capture — and replays the capture second
> by second. Every log entry is checked against four detection rules. When an
> alert fires, the console automatically computes the attack's impact (blast
> radius and the cheapest path to the most critical asset) with BFS and
> Dijkstra, and the operator can quarantine suspicious devices to cut them off,
> with full undo. Everything is drawn live in an SFML GUI.

If you only remember one sentence, remember that one.

---

## 2. Architecture and data flow

```
 data/network.txt ──> loadNetwork ──> Graph + AVL<DeviceInfo> ─┐
 data/blacklist.txt ─> loadBlacklist -> BST ───────────────────┤
 data/logs.txt ──────> loadLogs ────> Queue<LogEntry> ─────────┤
                                                               v
                     main.cpp loop: pop a LogEntry that is "due"
                                                               │
                                                               v
                          Detector.process(entry, alert)       │
                          (BST blacklist + AVL<IPRecord>)      │
                                                               │ new alert?
                                          ┌────────────────────┤
                                          v                    v
                              AVL<Alert> history        MinHeap<Alert> priority
                              Stack<UndoAction>         analyzeAttack(Graph, node)
                                          │            (BFS + Dijkstra + DFS,
                                          v             updates device status)
                                report_writer ──> data/report.txt
                                          │
                                          v
                            Gui (SFML): map, feed, inspector, buttons
                            main <── GuiCommand ── Gui
```

The most important design rule: **`main.cpp` is the only place where engine
state changes.** The GUI is a *view* plus a small command queue
(`GuiCommand`: select / quarantine / undo / pause). It can read the `Graph`
(read-only) but never touches the detector or the trees. That is what the
`GuiCommand` struct in `common.h` is for.

`common.h` is the shared contract of the four-member team: limits
(`MAX_NODES = 50`, `RECENT_ALERTS = 8`), thresholds (`WINDOW_SECS = 5`,
`PORTSCAN_PORTS = 15`, `FLOOD_REQUESTS = 100`), the structs (`LogEntry`,
`Alert`, `DeviceInfo`, `IPRecord`, `UndoAction`, `AttackAnalysis`), and the
IP packing helpers (`ipFromString` packs `a.b.c.d` into one 32-bit integer).

---

## 3. Data structures (M1/M2/M3) — what is stored where, and why

| Structure | File | Stores | Key ops | Complexity | Why this one |
|---|---|---|---|---|---|
| `Queue<T>` | ds/queue.h | the log entries waiting to be replayed | enqueue / dequeue | O(1) | logs must be processed in file order (FIFO) |
| `Stack<T>` | ds/stack.h | quarantine undo actions | push / pop | O(1) | undo is "last action first" (LIFO) |
| `MinHeap<T>` | ds/minheap.h | alerts ordered by urgency | insert / extractMin / peek | O(log n) / O(1) | the most critical alert must always be on top |
| `BST` | ds/bst.h | blacklist keys (exact IPs and /24 subnets) | insert / contains | O(h) | simple lookup set, worst case O(n) on sorted input (discuss this!) |
| `AVLTree<V>` | ds/avl.h | IP counters + alert history + device directory | insert / find / rangeQuery | O(log n) | self-balancing: height ≤ 1.44·log n even for sorted inserts |
| `Graph` | ds/graph.h | devices (nodes) + weighted links (adjacency lists) | addNode / addEdge / neighbors / setStatus | O(1)–O(degree) | the network *is* a graph; adjacency list is memory-cheap |
| `LinkedList<T>` | ds/linkedlist.h | each node's edge list | pushBack / head walk | O(1) / O(n) | adjacency lists need cheap pushBack + forward iteration |

All of these are hand written with `new`/`delete` and no STL containers —
that is a course requirement. Every destructor frees its nodes (no leaks),
and copying is disabled where a shallow copy would cause a double delete.

**Blacklist keys (memorize!):** an exact IP is stored as the IP itself; a /24
subnet is stored as `(1LL << 32) | (ip & 0xFFFFFF00)`. The extra bit makes
subnet keys sort apart from exact keys, so one BST holds both kinds.

**Alert ordering (memorize!):** `operator<` on `Alert` compares **severity
first** (CRITICAL=1 < HIGH=2 < MEDIUM=3 — *lower number = more urgent*), then
**earlier time** on ties. The MinHeap uses exactly this operator.

**History keys:** `historyKey(time, id) = time * 100000 + id` — keeps the AVL
of all alerts sorted in time order, which is how the report prints them.

---

## 4. Detection (M2) — the four rules

`Detector::process(entry, alert)` runs on every log entry:

1. **BLACKLIST** — the source IP is in the blacklist exactly → `CRITICAL`.
2. **SUBNET** — the source IP's /24 subnet is blacklisted → `HIGH`.
3. **PORTSCAN** — more than `PORTSCAN_PORTS` (**15**) *distinct* destination
   ports from one source inside `WINDOW_SECS` (**5 s**) → `HIGH`.
4. **FLOOD** — more than `FLOOD_REQUESTS` (**100**) requests from one source
   inside the 5 s window → `MEDIUM`.

Each source IP gets an `IPRecord` in an AVL tree (key = IP): the current
window start, request count, distinct-port list, and an `alertedMask` — one bit
per rule type, so a given IP can raise **at most one alert per rule type**
(no alert spam). The window resets when `time - windowStart >= 5`.

Good viva answer for "why a sliding/fixed window?": it bounds memory (one
record per source IP) and makes burst detection cheap — O(1) work per entry
after the O(log n) AVL lookup.

**Target device:** the destination IP is looked up in the AVL device directory;
unknown destination → `targetNode = -1` ("none" in the report).

---

## 5. Analysis (M3) — the three algorithms

For an attacked node `s` (called automatically when an alert fires, or
read-only when the operator clicks a device):

1. **BFS (Queue) — blast radius.** Level-order flood fill from `s`, skipping
   quarantined nodes. `reach[]` lists every device the attack can touch,
   `hops[i]` is the minimum number of links to it.
   Complexity **O(V + E)** — this is why BFS, not DFS: hop counts are the
   *shortest* link distances.

2. **Dijkstra (MinHeap) — cheapest path to the critical asset.** Expands the
   cheapest unfinished node first; edge weights are the link risk/latency
   (1..5 in `data/network.txt`). The first critical device popped from the heap
   is the nearest one; `prev[]` rebuilds `path[]`.
   Complexity **O((V + E) log V)**.

3. **DFS (Stack) — is any critical device reachable at all?** Deep search with
   an explicit stack (iterative, so no recursion-depth risk), one run per
   critical device.
   Complexity **O(V + E)** per run.

**Quarantine / undo:** `quarantineNode` pushes `{node, prevStatus}` on the undo
stack and sets the status to `QUARANTINED`; `undoQuarantine` pops and restores.
Quarantined nodes are invisible to BFS/DFS/Dijkstra, so quarantining the right
device visibly cuts the blast radius — that is the whole point of the demo.

**Status propagation:** `analyzeAttack` marks the attacked node `INFECTED` and
every reachable `SAFE` node `SUSPICIOUS`. Inspecting a node (clicking it) uses
the same three algorithms **without** changing statuses — merely looking at a
device must never mark it infected.

---

## 6. The GUI (M4) — what to say

* Built on **SFML 3.0** (`sf::RenderWindow`, `sf::Event` variant API,
  shapes and vertex arrays — no textures, no GUI library).
* **Fixed 1600×900 logical canvas, letterboxed** on resize
  (`view.setViewport`), so the layout is pixel-stable at any window size.
* The GUI reads the `Graph` read-only (node positions come from a **BFS-depth
  column layout** computed at startup — any `network.txt` lays out sensibly),
  and it receives per-frame snapshots (`GuiStats`), alerts and analysis
  results from `main`.
* Input: mouse events hit-test buttons → alert rows → nodes. Every action is
  emitted as a `GuiCommand` into a small ring buffer that `main` drains —
  the GUI never mutates engine state itself.
* Gradients are hand-built quads (vertex colours interpolate), link and path
  lines are 2-triangle strips, the path highlight has flowing dashes.
  Fonts: bundled **JetBrains Mono** (regular/medium/bold) with a Windows
  fallback (`C:\Windows\Fonts\consola.ttf`).

If asked "why mono font and dark colours?": it is a network operations
console — the visual language of real NOC/SOC tooling; monospace keeps IP
addresses and numbers in aligned columns.

---

## 7. Live demo script (2–3 minutes)

1. **Start** `CyberGuard.exe` from the repo root. Point at the map:
   "8 devices, 7 links; gold diamond = critical asset (DBServer); numbers on
   links are risk weights."
2. Let it play at **2x**: benign traffic streams by, time ticks in the header.
3. At **t=50** the first CRITICAL alert appears (blacklisted host probing the
   Firewall). The threat queue at the top of the feed shows the most urgent
   alert (MinHeap top). The map turns: Firewall red, blast radius rings appear,
   the gold path shows the cheapest route from the attack to DBServer.
4. Press **SPACE** to pause and **click WebServer**: "inspection is read-only —
   blast radius 7 nodes, cheapest path WebServer → DBServer cost 4."
5. Press **Q** to quarantine WebServer: the node gets hatched, the blast radius
   collapses to 0 — "the critical asset is cut off". Press **U** to undo.
6. Speed up with **4** to play out the rest (port sweeps, flood).
7. Press **R** to save `data/report.txt`, open it: "7 alerts, sorted by time,
   same names as the GUI."

If something goes wrong in the demo: pause with SPACE; the state is always
consistent because `main` applies changes atomically per event.

---

## 8. Likely questions — and crisp answers

**Q: Why AVL for the IP records and not a hash table?**
A: Course constraint (trees), and AVL guarantees O(log n) even for sorted IP
input where a plain BST degenerates to O(n). `rangeQuery` over IP ranges is
also natural on a BST.

**Q: Why is the blacklist a plain BST then?**
A: It is small and read-mostly (contains() checks). A fair follow-up answer:
we could swap it for the AVL tree without changing any other code — the
interface (insert/contains) is the same. Know that BST worst case is O(n)
on sorted keys.

**Q: Why MinHeap for alerts and not sorting?**
A: Alerts arrive over time; the GUI must always show the current most urgent
one. A heap gives O(log n) insert and O(1) peek — sorting would be O(n log n)
on every new alert.

**Q: Complexity of processing one log entry?**
A: O(log n) for the AVL lookups + O(MAX_PORTS)=O(1) for the port list + O(log n)
BST checks → O(log n) overall (n = number of distinct source IPs).

**Q: What happens when a quarantined node is on the path?**
A: All three searches skip quarantined nodes, so BFS blast radius shrinks,
Dijkstra reroutes (or reports no critical reachable), DFS confirms
containment. That is exactly what the demo shows.

**Q: What does the alertedMask do?**
A: One bit per rule type per source IP: an IP can raise at most one BLACKLIST,
one SUBNET, one PORTSCAN and one FLOOD alert — otherwise a flood would spam
hundreds of identical alerts.

**Q: Why integers for time and IPs?**
A: `LogEntry.time` is seconds (the capture's own clock) and `IPv4` packs
`a.b.c.d` into 32 bits — comparisons and keys become single integer ops.

**Q: How does the GUI stay decoupled?**
A: It only receives data and only sends `GuiCommand`s. `main.cpp` owns the
detector, trees and analysis calls. You can run the engine headless (the tests
do exactly that).

**Q: What was the hardest part?**
A: (M4) Keeping the GUI as a pure view — putting all mutation in main's loop —
and getting the SFML 3.0 event/view API right (letterboxed canvas). (M2) AVL
rotations and the four-rule order. (M3) rebuilding paths after Dijkstra with
`prev[]`. Pick your own honest answer here.

**Q: What would you improve?**
A: Honest options: live capture from a socket instead of a file; persistent
report history; hash-set for the blacklist; zoom/pan on the map for large
networks (MAX_NODES is 50 today).

---

## 9. File-by-file cheat sheet

| File | One-liner for the viva |
|---|---|
| `common.h` | shared contract: limits, thresholds, structs, IP helpers |
| `ds/queue.h` | FIFO of log entries; also BFS frontier |
| `ds/stack.h` | LIFO of quarantine undo actions; DFS frontier |
| `ds/minheap.h` | array binary heap; Dijkstra + alert priority queue |
| `ds/bst.h` | blacklist keys (exact IPs + /24 subnets) |
| `ds/avl.h` | self-balancing map: IP records, devices, alert history |
| `ds/graph.h` | adjacency-list network with device statuses |
| `detection/detector.cpp` | the 4 rules, windowed counters, alertedMask |
| `analysis/analysis.cpp` | BFS blast radius, Dijkstra path, DFS reachability, quarantine |
| `io/log_loader.cpp` | parses `logs.txt` into the queue |
| `io/network_loader.cpp` | parses `network.txt` into graph + device tree |
| `io/report_writer.cpp` | dumps the alert history to `data/report.txt` |
| `gui/gui.cpp` | SFML console: map, feed, inspector, buttons |
| `main.cpp` | the loop: feeds logs, applies GuiCommands, saves the report |

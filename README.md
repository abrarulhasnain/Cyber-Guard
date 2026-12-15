# CyberGuard — Network Defense Console

CyberGuard is a desktop network-security console written in C++ with an SFML 3.0 GUI.
It replays a captured traffic log over a small company network, detects hostile
traffic in real time, and helps the operator contain attacks by quarantining
devices — while showing exactly *why* each device matters (blast radius and the
cheapest path to the critical asset).

Everything from the data structures upward is hand written for this course:
no STL containers, no third-party engine code. The only external library is SFML
(window + drawing) and two bundled typefaces (JetBrains Mono + Space Grotesk, OFL licenses).

---

> **Repo layout:** this repository holds the C++/SFML project only.
> The showcase website lives in [raoqasim404/Vintage_](https://github.com/raoqasim404/Vintage_)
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

## Building (Windows)

Requirements: **SFML 3.0.0** at `C:\SFML-3.0.0` (the official GCC/MinGW build),
`g++` (MinGW) and PowerShell.

```powershell
.\build.ps1
```

If your SFML lives somewhere else:

```powershell
.\build.ps1 -Sfml "D:\libs\SFML-3.0.0"
```

Then run **from the repository root** (the app reads `data/` and `assets/` with
relative paths):

```powershell
.\CyberGuard.exe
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

## Data files

```
data/network.txt    network topology: "id name ip critical" + "a b weight" links
data/blacklist.txt  hostile addresses: "a.b.c.d" (exact) or "a.b.c.0/24" (subnet)
data/logs.txt       traffic capture: "time srcIP dstIP dstPort bytes"
data/report.txt     generated alert report (written by the app)
```

The bundled capture in `data/logs.txt` tells a story: quiet business traffic,
then a blacklisted host probes the firewall, a blacklisted subnet hits the PCs,
two port sweeps scan the router and the database server, and a flood buries the
web server — 7 alerts across all 4 rules.

## Project layout

```
src/common.h        shared contract (structs, thresholds, IP helpers)
src/ds/             hand-written Queue, Stack, MinHeap, BST, AVL, Graph, LinkedList
src/detection/      Detector: the 4 rules over a stream of LogEntry
src/analysis/       BFS / DFS / Dijkstra, quarantine + undo
src/io/             loaders (network, logs, blacklist) + report writer
src/gui/            SFML 3.0 console GUI (view + command queue)
src/main.cpp        wires everything together (the only place state changes)
tests/              unit tests for the data structures and each module
docs/               viva preparation notes (architecture walkthrough + Q&A)
assets/fonts/       JetBrains Mono (OFL, see LICENSE-JetBrainsMono.txt)
```

## Showcase site

The `docs/` folder is a static one-page site for the project (design adapted from the MIT-licensed
[Sillage template by 8B](https://8b.com/templates/sillage/), content and photography replaced).
GitHub Pages: **Settings → Pages → Deploy from a branch → `main` / `docs`** — the site then lives at
`https://raoqasim404.github.io/Cyber-Guard/`.

## Tests

```powershell
g++ -std=c++17 -Wall -Isrc tests\test_m1.cpp -o tests\test_m1.exe; .\tests\test_m1.exe
g++ -std=c++17 -Wall -Isrc tests\test_m2.cpp src\detection\detector.cpp -o tests\test_m2.exe; .\tests\test_m2.exe
g++ -std=c++17 -Wall -Isrc tests\test_m2_loader.cpp src\io\log_loader.cpp -o tests\test_m2_loader.exe; .\tests\test_m2_loader.exe
g++ -std=c++17 -Wall -Isrc tests\test_m3.cpp src\analysis\analysis.cpp src\io\network_loader.cpp -o tests\test_m3.exe; .\tests\test_m3.exe
```

Details: see `tests/tests.md`.

## Team

| Member | Modules |
|---|---|
| M1 | core data structures (Queue, Stack, MinHeap) |
| M2 | BST, AVL tree, Detector, log/blacklist loaders |
| M3 | Graph + LinkedList, analysis (BFS/DFS/Dijkstra), network loader |
| M4 | SFML GUI, main application loop, demo data, docs |

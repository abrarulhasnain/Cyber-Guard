# Focused test cases

Small log captures that each exercise one detection rule. Copy a case over
`data/logs.txt` (and the matching blacklist below over `data/blacklist.txt`)
to replay it in the console.

| Case file | Rule exercised | Expected alert |
|---|---|---|
| `blacklist-case.txt` | exact blacklist + /24 subnet | BLACKLIST CRITICAL (45.33.12.7), SUBNET HIGH (185.220.101.50) |
| `portscan-case.txt` | port scan | PORTSCAN HIGH — 16 distinct ports from 10.0.0.9 within 5 s |
| `flood-case.txt` | flood | FLOOD MEDIUM — 101 requests from 10.0.0.44 within 5 s |

Blacklist used by the cases:

```
45.33.12.7
185.220.101.0/24
```

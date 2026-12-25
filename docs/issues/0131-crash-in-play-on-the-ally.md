---
id: 0131
title: Crash in play on the Ally
status: resolved
created: 2026-12-08
closed: 2026-12-09
---

# 0131 — Crash in play on the Ally

User, 2026-12-08: Tomba 2 crashed on the Ally. Build main `5bc8da71`; evidence in the main checkout's
`scratch/crash-ally-1208/` (log, journal, settings, the session's `pad_session.pad` and card).

The log ends `dispatchObj: guest call 0x80019064 to return address 0x801087DC refused` and
`guest fault at 0x80019068`. Replaying the recorded session with its settings and card faults the same way, at
pad frame 2505: Tomba reaches the nest holding the chicks ("Where is the Bird's Nest?"), A00's FUN_80126C00 calls
FUN_80127510(owner, 0x38/0x39), and the spawned event child is stamped with handler `0x80019064`, which is not code.

Cause: the native A00 spawners `0x80127510`, `0x8012763C` and `0x80127720` (`game/ai/beh_toy_spawn_family.cpp`)
wrote `0x80019064` to child+0x1C. The guest writes `lui 0x8012; addiu 0x6264` (at 0x80127564, 0x80127674,
0x80127764), FUN_80126264, the cluster's state dispatcher; the native's comment had summed the halves wrong.

Fix: the three spawners stamp `0x80126264`. Shown: the same replay stores `[800EE96C]=80126264` from pc 0x80127510
at f2507 and runs on to its 4500-frame cap with exit 0 (`scratch/crash/run22.log` in the crash lane).
Charles co-op, better fire, boss and down-attack code are not involved.

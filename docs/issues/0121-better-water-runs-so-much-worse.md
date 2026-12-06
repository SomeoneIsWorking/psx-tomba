---
id: 0121
title: Better water runs so much worse, and its host packets overflow
status: resolved
created: 2026-12-06
---

# 0121 — Better water runs so much worse, and its host packets overflow

User, 2026-12-06, on the Ally, after better water (`PSXPORT_TOMBA2_BETTER_WATER = 1`) was turned on for them:
it runs much worse now.

## Measured

On the Ally with the installed player build (main 9432e6ea, psxport a827e998), hidden and unpaced,
`PSXPORT_DEBUG=perf`, the water-pump area (layout 14), 400 logic frames standing still, the user's settings; only
better water changed (Minsn per logic frame; GPU work per present):

| | game-logic | replay | present | other | render thread | all threads | draws | binds | target syncs | ktri | upload KiB |
|---|---|---|---|---|---|---|---|---|---|---|---|
| off | 25.7 | 21.2 | 5.2 | 8.0 | 28.8 | 90.2 | 411 | 327 | 31 | 2.8 | 492 |
| on | 49.8 | 49.3 | 23.3 | 31.5 | 80.7 | 234.9 | 1,007 | 399 | 623 | 6.8 | 1,344 |

The user's sessions then aborted in A00, 13 s and about 50 s after Continue:

```
[host-packets:error] insert of 12 word(s) after node 0x000D2528 of table 0x800EC114 refused at field 332: 29279 of
  32768 packets, 0 of 32768 replacements, 294905 of 294912 words and 0 of 8192 moves held
[host-packets:error] insert of 9 word(s) after node 0x000D2B30 of table 0x800EA0A4 refused at field 1172: 29320 of
  32768 packets, 0 of 32768 replacements, 294911 of 294912 words and 0 of 8192 moves held
```

## Cause

No insert outlives its frame. `HostPackets` drops a table's inserts at its `ClearOTagR` and walked packets at the next
walk, so with Tomba's two ordering tables it holds two frames of water by design. Better water simply drew too much:
every record a fixed 8x8 lattice plus a caustic layer cut to its outline, about 120 packets a record, 23.5k a field at
the pump. Far records multiply on screen, so a wider view of the sea filled the 32,768-packet store. The same far,
thin cells folded or collapsed when snapped to pixels, and each such blend over its own cell synced the target.

## Fix

`game/render/water_surface.cpp` (plan 0075 Cost): cells per edge by world length, halved by screen length with a
morph, the caustic cut from the record's own cells and faded out where its tile gets small. The store is unchanged.

## After

Same machine and settings, from the issue's save at the water-pump spot (a different view from the numbers above, so
its own off run is the base); Minsn per logic frame, GPU work per present:

| | game-logic | replay | present | other | render thread | all threads | draws | binds | target syncs | ktri | upload KiB |
|---|---|---|---|---|---|---|---|---|---|---|---|
| off | 30.1 | 26.2 | 7.1 | 10.2 | 47.7 | 122.7 | 719 | 599 | 66 | 5.3 | 824 |
| on, before | 71.3 | 73.4 | 37.2 | 46.7 | 151.0 | 381.7 | 2,495 | 703 | 1,823 | 14.8 | 2,816 |
| on, after | 34.1 | 30.9 | 9.8 | 13.8 | 61.9 | 151.0 | 815 | 631 | 163 | 6.8 | 1,104 |

Host packets fell from 23.5k to about 2.1k a field there. Off is unchanged; two runs with it on gave identical
presents. In the pool crop, the water looks the same as the installed build's.

The pump report's pad replay from boot, with the user's settings and better water on, reproduces the abort on the
installed build (insert refused at field 898, 30,729 packets held). With the fix it runs 2,003 fields with no refusal.
All-threads cost there was 146.8 off and 176.2 on (p50; p99 171.2 off and 213.9 on); target syncs were 67 and 149
(p99 102 and 495).

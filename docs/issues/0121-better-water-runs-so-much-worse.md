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

## The replay's spike

That replay still peaked at 495 target syncs a present (p99), against 102 with better water off. The cause was the
falls: they still drew a fixed 8x8 lattice in both layers. Far away, their thin cells folded and synced. Skipping the
fall lattice alone dropped p99 to 133. The falls now split their edges as the rest of the water does. Drawing each
depth slot's caustics after its run of water records saved only 3%, because runs of water records sharing a slot are
short, so it was dropped. Edges also now count the surface as a low eye flattens it, so far cells stay thick.

Same machine and settings, clean build (Minsn per logic frame, p50, with p99 where it matters; GPU work per present):

| | all threads | render thread | game-logic | replay | draws | target syncs | upload KiB |
|---|---|---|---|---|---|---|---|
| pump spot, off | 122.7 | 47.7 | 30.1 | 26.2 | 719 | 66 | 824 |
| pump spot, on | 129.0 | 49.8 | 31.7 | 28.0 | 751 | 104 | 872 |
| replay, off | 146.8 (p99 170.7) | 56.1 | 34.6 | 30.7 | 719 (p99 975) | 67 (p99 102) | 1,056 |
| replay, on | 153.1 (p99 178.3) | 59.2 | 36.2 | 32.2 | 751 (p99 1,007) | 100 (p99 141) | 1,120 |

There were no refusals or watchdog stops. Two runs with it on gave byte-identical presents. The fall and pool crops look
the same as the installed build's.

## Per pixel (2026-12-08)

The report of issue 0126 (the waterfall area past the town) measured 1.98x water-off with better water on, against
1.05x at the pump. Its view holds many water, foam and fall records behind the cliffs. They are never seen, but each
was still cut into its lattice and caustic cells. The cost was in the cells, not in the pixels.

Now water and foam records stay the guest's one packet and record.frag shades them per pixel (plan 0075 Cost, Per
pixel). Bent quads get one plane per triangle. Falls are split only where their carried tile wraps.

Fedora, from the 0126 report's state (r1) and the 0127 report's state (r2, the open sea), unpaced, `ires=0`, fps60,
sink 3840x2160, 40 frames, `PSXPORT_DEBUG=perf`. Figures are Minsn per logic frame (p50) and draws per present:

| | all threads | render thread | draws |
|---|---|---|---|
| r1, off | 97.5 | 37.7 | 623 |
| r1, lattice | 192.9 | | |
| r1, level water per pixel | 146.8 | | |
| r1, water and foam per pixel | 124.8 | 52.4 | 679 |
| r1, bent quads and falls too | 100.7 (1.03x) | 38.8 | 671 |
| r2, off | 46.7 | 19.1 | 149 |
| r2, on | 47.7 (1.02x) | 19.4 | 169 |

Each state was run twice with better water on and twice with it off. Each pair gave byte-identical presents.

The near sea matches the lattice's in a crop. The falls at A00 entry 2 flow with no seams, and the foam is as white as
the guest's.

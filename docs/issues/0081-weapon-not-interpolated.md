---
id: 0081
title: Tomba's weapon does not look interpolated
status: resolved
created: 2026-12-01
---

# 0081 — Tomba's weapon does not look interpolated

Status: fixed (reported 2026-11-27, Fedora). Owner: `game/core/frame/draw_motion.cpp` `DrawMotion`.

## Reported
"it might just be me but it doesn't look like Tomba's weapon is interpolated" — marked x 41–77 %, y 10–42 %. Report
`~/.config/tomba2/bug-reports/20261127-124917-it-might-just-be-me-but-it-doesn-t-look-like-tom` (pad frame 4081).

## Cause
The blackjack is a node of Tomba's own four-node pool at 0x80100690 (stride 0x108, cleared with him by FUN_8007A810,
free list 0x800F273C), drawn by the W4 walk with its chain quad (FUN_8003B704) from his hand record to the node's
position. `DrawMotion` tracked the five typed pools of FUN_800798F8 but not this one, so every in-between drew the
mace and the chain's far end at the later tick under the halfway camera. Replaying the report's pad recording
(fps60 dump, fences 4638-4651), each in-between put the mace 10-17 px past the next real frame.

## Fix (2026-12-01)
The weapon pool is a node pool of `DrawMotion` (position, angles and world matrix, live by +1, keyed by +0x08).
On the same replay the mace in each in-between now lies about halfway between its neighbours (984, 1106, 1219;
1540, 1515, 1490 px) with the chain on the hand (`scratch/repro/c0081f/dump`).

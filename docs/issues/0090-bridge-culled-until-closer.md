---
id: 0090
title: Bridge culled until Tomba walks closer
status: resolved
created: 2026-12-02
---

# 0090 — Bridge culled until Tomba walks closer

User, 2026-12-02, Ally (report `20261202-141109`, pad frame 6769): the bridge is culled and appears only after a few
more steps.

Marked: the top-right corner by the cliff in the fishermen's town, where the bridge should show.

## Cause
The bridge (node of `FUN_80134FD8`, type 1) is kept by the object cull, but A00's bridge renderer `FUN_801341E8`
skips its mesh while Tomba stands in sector 1 with x (`0x1F800160`) below 0x2A95: from there the 4:3 view never frames
it (tomba2-decomp `sector-visibility-gates.md`). At the report Tomba is in sector 1 at x 10725.

## Fix
`RopeBridgeDraw` (`game/render/rope_bridge_draw.cpp`) takes `objListWalk2`'s mode-0 arm and draws the mesh where the
body would skip it, then runs the body for the ropes; the object cull that queued the node decides. Shown at the
report's state: the bridge and its ropes draw in the top-right corner, and stay drawn on a walk right across x 10901
(`scratch/i0090/cmp.png`, `fixwalk.png`).

## Resolution

0ba835b0: `RopeBridgeDraw` draws the bridge mesh wherever the object cull keeps it, past the sector gate in `FUN_801341E8`.

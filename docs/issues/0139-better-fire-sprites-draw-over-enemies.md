---
id: 0139
title: Better fire draws its flame sprites over enemies
status: open
created: 2026-12-16
---

# 0139 — Better fire draws its flame sprites over enemies

User report, 2026-12-16 (Ally): with the better-fire mod on, flame sprites appear on top of an
enemy instead of behind or around it. Owner: `game/render/better_fire.cpp` (G007).

## Checked 2026-12-16: not reproduced

Every packet the mod adds (the earlier frame's share, the sway rows, the embers, the sprite cross-fade) is inserted
right after the guest's own flame packet in its slot (`HostPackets::insertAfter`), and the art replaces only that
packet's texels, so the mod's flames keep the retail flame's OT place. Enemies are not depth-marked, so slot order is
all that layers them.

- A01's fire-spirit blob (`warp 1/0`, Tomba spotted at x 1700; the flame node at 2304,-6128,9024, parent handler
  `0x8011B91C`; state `scratch/i0139/enemy.state`): the retail flame is drawn over the blob as well. It hangs 0x30
  above its parent and sorts 50 buckets nearer (`(SZ3 >> 2) - 50`, fire.md). Freeing the flame in a retail run leaves
  the blob plain red (`scratch/i0139/cmp4.png`). Over the blob's body the flame adds mean RGB (43, 101, 34) in retail
  and (43, 101, 33) with the mod; above it, (28, 7, 1) and (26, 6, 1). The 60 fps presents show the same thing
  (`scratch/i0139/seq.png`).
- A06's blue fire (`warp 6/3`) and the Flame Pig fight (`boss 0`, 40 shots 15 frames apart, mod on and off): the
  layering is the same with the mod on and off.

Still open: the report's own place or enemy is needed (a bug report with its state).

2026-12-22: issue 0155 fixed one way this can happen: a fire was moved past nearer models that write no depth whenever a
depth writer (an item, a chain) was drawn later over it. Whether that was this report's case is not known.

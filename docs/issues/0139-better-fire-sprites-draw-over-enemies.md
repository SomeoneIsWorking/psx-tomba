---
id: 0139
title: Better fire draws its flame sprites over enemies
status: resolved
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

## Resolved 2026-12-24

Reproduced. psxport's `orderEntries` (`record_entry_order.cpp`) moves a fire after the last later depth writer over its
bounds: here a chain or a pulley. It stopped at a nearer opaque polygon only when that polygon was nearer than the depth
the fire is *tested* at, and `BetterFire::draw` puts that depth in front of the fire (200 view units plus its half
width, about 430 for the pillar and the door fire). Enemies, Tomba, crates and signs inside that gap were passed, and a chain or pulley
inside it lost its own depth test, so the fire covered them all. The search now ends at any later opaque primitive wholly
nearer than the place the fire stands at, whether it writes depth or not; one at no known depth counts as nearer.

Rows: before, after, better fire off.

- The pillar over the lava with fire blobs held in front of it by writing their places (state `20261220-210743`; 16 real
  presents and 16 in-betweens): before, the fire swallows the parts of the blob it was moved past; after, blob and
  pulley cover the fire as in the original. A blob held behind the pillar still has the fire over it.
  `scratch/i0139/fire_over_enemy.png`. The pulley alone was wrong there without any staging.
- `warp 1/1`, walking right into the pit: a tongue of the pit's fire was drawn over the block nearer than it.
  `scratch/i0139/door.png`.
- Every entry of A01, A06's 3 and 4 and the Flame Pig fight, 180 samples of 6-12 presents, before against after: 177
  identical, the other three are `warp 1/1` (two, the block again) and `warp 1/14`, where the flame a flying pig carries
  covered the bomb and the wing in front of it and no longer does. `scratch/i0139/warps.png`, `other_places.png`,
  `flame_pig.png`.

Cost at the pillar (400 logic frames, two runs each): all threads 120.4 to 119.9 M instructions a logic frame, as
entries before the first fire are no longer collected; GPU shaded pixels unchanged, draws +0.04 %.

Not reached: the Flame Pig's fire wall and Tomba burning.

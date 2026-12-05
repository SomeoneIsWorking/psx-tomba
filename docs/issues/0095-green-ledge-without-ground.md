---
id: 0095
title: Green ledge has no ground collision
status: resolved
created: 2026-12-02
---

# 0095 — Green ledge has no ground collision

User, 2026-12-02, Ally (report `20261202-142045`, pad frame 21545): "this green part has no ground collision".

Marked: the grass ledge at the cliff edge left of Tomba, by the sea (the same place as 0091).

## Finding (2026-12-03)

Walking left from the report state stops Tomba at x 3322 with `SOLID_OBJECTS` on and off: the beach fence's wall line
(`0x48` in sector 1's first cell), not a port mod. Jumping clears it; the ledge beyond then had no floor (below).

## User direction (2026-12-03)

User, 2026-12-03 (device not named): "Fence should block tomba yes, in the vanilla game there is also a invisible
wall on top of the fence which I think you removed (which is good). So if you remove the invisible wall then fence
can still block and we just jump over the fence".

So: the fence keeps blocking a walk, the invisible wall above it stays gone, Tomba can jump over the fence, and the
green ledge beyond it gets ground to land and walk on.

User, 2026-12-03 (device not named), on "Making it walkable would be a design change; say if you want it": "There is
visible geometry there, it's a no brainier that it should behave as geometry if we are actually making that part
accessible". So the ledge's drawn ground is its floor: Tomba lands and walks on it where it is drawn.

## Fixed (2026-12-03)

Cause: the ledge beyond the fence lies over sector 51, plan 0068's sea run (`SeaSector`), whose cells were all one
water line at y -128. Tomba jumped the fence and fell through the grass into the sea.

`SeaSector` now builds each cell of its runs from the drawn ground (`GroundSurface`: the highest upward-facing
triangle of A00's ground map at the cell's edges). Ground above the sea is a floor of the beach's own kind (0x301)
from the cell's entry edge to its exit; below or without it, the water line. Along the beach's run at z 3968 that is
the grass ledge at y -688..-704 (x 2752..3199), the cliff face down to the sea (x 2432..2751), then water.

Walls use the game's own wall lines (tomba2-decomp 3644fa8, `collision-sectors.md` Walls): the beach fence's
`0x48` stops a walk toward the ledge; its mirror `0x24` in the sea run's last cell stops a walk from the ledge back
toward the beach. Both stand 300 units over the ground, so a jump clears them either way. Where the ground rises out of the
sea its first cell carries a wall from the sea up to the ground, facing a swimmer, so swimming stops at the foot of
the cliff instead of passing through it.

Proof (report 142045's state, then `door 1 0` and `spot 0 0 1 3400 -704 3968` so A00 loads with the new table; sea
swim on), `scratch/i0095/fix/proof_sheet.png`:

- walking left on the beach stops at the fence, x 3322;
- a jump over it lands and stands on the ledge (x 2781, y -829: the ledge floor less his 140-unit body offset);
- walking right on the ledge stops at the fence, x 3075; a jump clears it back onto the beach;
- walking left off the ledge runs down the cliff into the sea; with the Swimming Pig Suit he swims, and swimming back
  stops at the cliff foot, x 2371.

User, 2026-12-03 (device not named), on the proof frames: "Why does he stand leaned?" (standing on the ledge and at the
fence from the ledge side). Cause: the sea run's floor tangents were built with the rise multiplied unsigned, so each
cell's tangent byte was garbage (64, 22..118, 0) and `Tomba_floorTangent` pitched him as on a steep slope. Fixed in
the same change: the ledge's tangents are (64, -2..-3, 0), his pitch `0x1F8001A2` there -21..-31 against 216..700
before, upright in `scratch/i0095/fix/stance_sheet.png`.

The ledge exists only with "Swim in the open sea" on; off, retail's run end at x 3200 still holds Tomba on the beach.

## Resolution

4a556192: `SeaSector` builds the sea run's cells from the drawn ground (`GroundSurface`), with the fence's wall lines blocking both ways.

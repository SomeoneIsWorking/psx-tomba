---
id: 0175
title: The port owns every area's list of ground cells, with no limit of its own
status: in-progress
created: 2026-12-24
---

# 0175 — The port owns every area's ground list

The user, 2026-12-24: how many ground cells can be listed at once is the port's to decide, not the 1999 game's.

## Built

1. `GroundFootprint` gathers every area's cells and SOP's host-side, whatever their number, and writes the first 0xFE to
   the guest's list for any guest reader left. The 21 area gathers and SOP's are one rasterizer body; the areas differ in
   the cell test (A00, A01, A06), the column limits (A01 stage 0x15, A0L) and the width of the triangle's corners
   (A0A, A0G to A0J store s16, the others s32). Those are its `Area` data.
2. `SceneryWalk` is the one cell loop for all of them: the area's record emitters and what it steps before and after its
   cells are data.
3. `gatherFitting` is gone.
4. The other fixed sizes, at the draw distance's highest (1000%):

| fixed size | largest use seen | limit |
|---|---|---|
| packet pool half | 77,648 bytes (A00, 16:9); the ride 57,600 at 16:9, 68,676 at 21:9 | 163,840 bytes; not a limit |
| ordering table | reached | its 0x800 buckets end at a view depth of 16384 units; **this is now the limit** |

Reading the corners as s32 everywhere, as the port did before, lost the floor of the volcano arena: issue 0176.

## Numbers

Most cells listed 150 frames after entry 0 at 16:9 and 1000%: A00 278, A01 130, A02 112, A03 1250, A04 79, A05 54,
A06 64, A07 172, A08 56, A0A 93, A0B 91, A0C 16, A0D 199, A0E 107, A0F 143, A0G 15, A0H 30, A0I 27, A0J 33. The ride
at 21:9 lists 1314, the most seen. A0D's own 4:3 game gathers 281 against its 254 slots in the arena's intro.

Cost on the ride (332 logic frames from a saved state, 16:9, in-betweens on, Ally, two runs a side, spread 0.1% or less
on the frame; at 1000% the old side is two runs too), million instructions per logic frame against 0173's build, which
cut the list to 254:

| draw distance | frame before | frame after | change |
|---|---|---|---|
| 100% (default) | 35.8 | 38.9 | +8.6% |
| 1000% | 35.1 | 48.1 | +36.9% |

GPU work rose 0.5% or less, since nearly all the added cells lie past the ordering table's depth: they are transformed and then
dropped. The triangle count is the same at 100% and at 1000%. The audio phase's count rose too (1.65 to 1.86); why was
not looked into.

Pictures at 4:3 with the draw distance off, areas 0 to 21, entry 0 plus 150 frames: byte-identical to the build before,
in two runs. A09 has no gather; A0K and A0L listed no cell there nor at entries 1 to 3, so their loops drew nothing.

## Left

- Ground past a view depth of 16384 units is listed but not drawn by most emitters, so a draw distance beyond that adds
  cost and no picture. Either put those records in the farthest bucket, far cells first, or leave cells wholly past the
  depth out of the list. The first shows what the setting promises and changes far views in many areas.
- A0K's and A0L's loops with cells in the list have not been seen drawing.

## Done when

- The mine cart ride at 16:9 and 21:9 with the draw distance at its highest shows every cell of its view, whatever the
  count. (Every cell is listed; those past 16384 units are not drawn.)
- Every area's entry picture at 4:3 with the draw distance off is byte-identical to before. (Done, but for A0K and A0L,
  which listed nothing.)
- The cost at the longest list is measured and recorded. (Done.)

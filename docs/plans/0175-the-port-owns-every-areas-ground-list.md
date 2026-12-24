---
id: 0175
title: The port owns every area's list of ground cells, with no limit of its own
status: done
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
| ordering table | reached | its 0x800 buckets end at a view depth of 16384 units (25.6 cells) |

5. `FarGround` settles what lies past that depth:
   - A cell with every corner past it is left out before its records are projected. Most emitters dropped those records
     anyway, after paying for them, so no picture changes.
   - With the draw distance above its default (100%), those cells are drawn too. The area's own emitters run over them;
     their packets go to host lists, are sorted deepest first and are drawn in bucket 0x7FE before what the guest linked
     there. So far ground lies behind every nearer piece, and over only what the guest puts in the last bucket, 0x7FF.
   - Capped at the table's depth, as data in `SceneryWalk`'s pairs (`reach`): the mine cart ride (A03), whose walls
     fade to black by about 11600 units while its GT3 records do not fade, so far ones would hang in the dark; A04's
     thawed pair (0x801175FC) and A05's plain pair (0x8013484C), still guest code that drops the depth itself.

Reading the corners as s32 everywhere, as the port did before, lost the floor of the volcano arena: issue 0176.

## Numbers

Most cells listed 150 frames after entry 0 at 16:9 and 1000%: A00 278, A01 130, A02 112, A03 1250, A04 79, A05 54,
A06 64, A07 172, A08 56, A0A 93, A0B 91, A0C 16, A0D 199, A0E 107, A0F 143, A0G 15, A0H 30, A0I 27, A0J 33. The ride
at 21:9 lists 1314, the most seen. A0D's own 4:3 game gathers 281 against its 254 slots in the arena's intro.

Cost on the ride (352 logic frames from a saved state, 16:9, in-betweens on, Ally, two runs a side at 100%, spread
0.1% or less), million instructions per logic frame:

| draw distance | 0173's build, 254 cells | every cell, none left out | now | now against the last |
|---|---|---|---|---|
| 100% (default), frame | 32.4 | 34.6 | 28.4 | -18% |
| 100%, all threads | 44.1 | 46.3 | 40.2 | -13% |
| 1000%, frame | | 50.1 | 29.7 | -41% |
| 1000%, all threads | | 61.7 | 41.4 | -33% |

The audio phase's rise (1.58 against 1.75 here, 1.65 to 1.86 before) is a shift between phases, not more sound work.
The SPU mixes up to the guest clock at each register access, and the audio phase mixes what is left of the field. The
old cell loop ran as guest code and spent guest time (50.0M guest instructions against 29.0M over the run), so more of
the mixing fell in the game-logic phase. The two builds with the native loop agree at 1.751 though their ground costs
differ by 6M a frame.

Pictures at 4:3 with the draw distance off, areas 0 to 21, entry 0 plus 150 frames: byte-identical to the build before,
in two runs. A09 has no gather; A0K and A0L listed no cell there nor at entries 1 to 3, so their loops drew nothing.

## Far ground, checked

At 1000%, 16:9, every entry of A00, A01, A02, A04, A05, A06, A0D and A0E was visited (90 frames each). Ground past the
depth comes into view at A00's entries 3, 4, 5 and 6 (37 to 420 records), A01's entry 2 and A06's entry 2; nowhere
else. At entries 3, 4 and 6 of A00 and those two of A01 and A06 the picture is identical to the build that dropped it,
with "True depth" on and off: it lies behind nearer ground or beside the picture. Drawn in front as a test, with "True
depth" off, it shows a few thin slivers of far cliff at A00's entries 3 and 4 and nothing at the others. So nothing far
covers anything nearer there, no backdrop is covered, and no area needed a cap for its look. A spot
where the far ground can be seen has not been found; a view from a height during play may show one. The debug warp to
A00's entry 5 shows raw video memory in every build and proves nothing.

## Left

- A0K's and A0L's loops with cells in the list have not been seen drawing.
- A04's thawed pair and A05's plain pair past the table's depth need those two pairs native first.

## Done when

- The mine cart ride at 16:9 and 21:9 with the draw distance at its highest shows every cell of its view, whatever the
  count. (Done, to the depth its darkness ends at.)
- Every area's entry picture at 4:3 with the draw distance off is byte-identical to before. (Done, but for A0K and A0L,
  which listed nothing.)
- The cost at the longest list is measured and recorded. (Done.)

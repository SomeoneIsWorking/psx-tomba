---
id: 0098
title: Ground and pole culled under a bird
status: resolved
created: 2026-12-02
---

# 0098 — Ground and pole culled under a bird

User, 2026-12-02, Ally (report `20261202-142501`, pad frame 26158): "bird shows but grround and pole is culled".

Marked: the right edge of the screen: the bird is drawn, the ground below it and the pole between are not.

User, 2026-12-03, Fedora (after the ground fix): "The bird is on a pole".

Status: fixed (2026-12-03). Owners: `game/render/ground_footprint.cpp` `GroundFootprint::cellDrawn` (ground), `game/render/open_parts.cpp` `OpenParts` (pole).

## Reproduction (2026-12-03)
The report's `state.bin` at 16:9 and 21:9: below the bird, at the bottom right, a sky-coloured wedge cuts the far
island's ground between its path and a thin green rim (`scratch/i0098/edge_s.png`). The bird (A00 node `0x800FE268`, behaviour `0x80131D08`, part 1,
at 12806, -2635, 3968) perches on a pole that is not drawn.

## Cause
`GroundFootprint::cellDrawn` let A00's visibility bits decide every cell inside the gather's margin-widened triangle.
The prepass casts that triangle at ±40 degrees, wider than the 4:3 frame's 24.6, and the bits fit the ground to the 4:3
frame (tomba2-decomp `sector-visibility-gates.md`). So the cells of the island top that show only in the wide margin,
(18,5), (18,6) and (19,6) at about 30 degrees right of the view axis, were dropped. Ignoring the bits fills the wedge.

## Fix
The bits decide only the cells that the 4:3 frame's wedge touches. That wedge is the prepass triangle moved to the camera's
own place (the apex is its cell, rounded) and narrowed to the frame's 160 / H. Every other cell of the opened triangle
is drawn, as past the draw distance (0089). At the report's state the path and grass run to the right edge at 16:9 and
21:9, and 4:3 is unchanged (`scratch/i0098/cmp_fix3.png`, `fix43.png`). Cost at that state, 16:9, two runs per
build (identical within each build): game logic 31.46 → 32.24 and replay 30.15 → 30.93 Minsn per logic frame. Draws
and triangles per present did not move.

## The pole (2026-12-03)
Node `0x800FE268` has two parts. Part 0 is the pole, model `0x801E28B0`, with its foot at (12800, -1235, 3968) and an
identity matrix. Part 1 is the bird, 1400 units higher. Both parts go through A00's `FUN_80146478`, and the pole's
polygons in view pass the GTE flag and fail only the backface test (`OverlayGt3Gt4::emitGt4`). The pole model is a V:
two faces from an edge at z -30 out to x ±35 at z +30, plus a top triangle. The +z side is open. From the report's
camera (+z, about 30 degrees right of the pole) both faces point away, so the pole draws nothing. Retail never frames
the pole from this side, because it shows only in the 16:9 margin.

User, 2026-12-03, Fedora, choosing between back faces only in the margin, everywhere, or retail: "Back faces
everywhere, this could also explain the huge gaps when viewing the village from away (with extended draw)".

User, later the same day: "Sorry I misunderstood you before, I don't want backfaces on anything, you should instead fix
the geometry for things that are open on the back". Decision: no back faces; open geometry is closed (plan 0072). The
village's gaps from afar with the extended draw distance are traced next.


User, 2026-12-03, Fedora, on the back-face build at the report's state, with a crop of the pole's foot: "this is not
right right? (pole/ground)". It is not. Drawn from the open side, the V is a trough: its inner faces show, and the
ground inside the V lies in front of the apex, so the foot reads as a notch (`scratch/i0098/backface_base.png`). Back
faces show an open model's inside, not a solid one.

## Pole fix
`OpenParts` (plan 0072) closes the pole: its faces all lie on its convex hull, so the open side is covered by the two
faces behind it projected onto it, each with its own bark. At the report's state the pole stands solid on the path
with a straight foot and the bird on top, at 16:9 and 21:9 (`scratch/i0098/cap3/pole.png`); 4:3 is unchanged.

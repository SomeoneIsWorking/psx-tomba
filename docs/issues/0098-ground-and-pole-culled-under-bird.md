# 0098 — Ground and pole culled under a bird

User, 2026-12-02, Ally (report `20261202-142501`, pad frame 26158): the bird shows but its ground and pole are culled.

Marked: the right edge of the screen: the bird is drawn, the ground below it and the pole between are not.

Status: fixed (2026-12-03). Owner: `game/render/ground_footprint.cpp` `GroundFootprint::cellDrawn`.

## Reproduction (2026-12-03)
The report's `state.bin` at 16:9 and 21:9: below the bird, at the bottom right, a sky-coloured wedge cuts the far
island's ground between its path and a thin green rim (`scratch/i0098/edge_s.png`). The bird (node `0x800FC9E0`,
behaviour `0x80121978`, at 14592, -2698, 576) is flying over open sea. Nothing in the node pools stands under it, so
there is no pole to draw. The vertical strip the report marks is that sea.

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

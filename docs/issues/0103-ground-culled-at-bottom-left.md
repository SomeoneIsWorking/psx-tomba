---
id: 0103
title: Ground culled at the bottom-left corner
status: resolved
created: 2026-12-03
---

# 0103 — Ground culled at the bottom-left corner

User, 2026-12-03, Ally (photo of the screen, area circled): "You gotta eliminate these culling issues sooner or later".

Photo: the village, near the ladder tower and the catapult, the "Use ↑ + B" prompt showing. At the bottom-left corner
of the 16:9 frame a triangle of grass is missing and the sea shows through it. Kept as `scratch/i0103/report.jpg`.

The user wants the class gone, not this one spot: nothing retail culls to its 4:3 frame may be missing in the wide
frame. Related: 0078, 0098 (ground cells, `GroundFootprint`), 0080, 0082, 0090 (objects).

Status: fixed (2026-12-03). Owner: `game/render/ground_footprint.cpp` (`GroundFootprint::cellDrawn`).

## Reproduction
The spot of report `20261120-200956` (0078, same net wall; its state is format 1, which this build refuses): Tomba's
node (`0x800E7E80` + 0x2C, 16.16) at (9825, -1102, 5344), sector 10. From report `20261202-142501`'s state,
`spot 0 0 10 9825 -1102 5344`, 120 frames, then Left held 40 frames: at 16:9 the bottom-right corner shows the sea
through a missing ground cell beside the pond (`scratch/i0103/s7/br.png`); the camera there mirrors the photo's.

## Cause
`GroundFootprint::cellDrawn` tested only a cell's low corner against the gather's opened triangle. Near the apex the
triangle is narrower than a cell, so a cell the gather visits and the frame shows, partly inside the triangle, was
dropped whenever that one corner lay outside. The 16:9 bottom corners reach exactly those cells. Ignoring A00's
visibility bits left the gap; drawing every visited cell filled it.

## Fix
A cell is in reach when the opened triangle overlaps its square (`Triangle::touches`, a separating-axis test). The
4:3 wedge test is unchanged. At the repro the pond and grass reach both bottom corners after a 20- and a 40-frame
walk (`scratch/i0103/fix/br.png`, `fix20/a.png`); at 4:3 the frame shows no new or missing ground
(`scratch/i0103/cmp43.png`, HEAD above, fix below; the walk's timing differs between runs, so pixels are not compared).

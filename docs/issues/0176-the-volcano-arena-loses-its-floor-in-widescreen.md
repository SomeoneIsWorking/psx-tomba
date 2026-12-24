---
id: 0176
title: The volcano arena loses its floor in widescreen
status: resolved
created: 2026-12-24
---

# 0176 — The volcano arena loses its floor in widescreen

Found while building plan 0175. In A0A (`warp 10/0`) at the default draw distance, half the arena's floor and lava was missing at
16:9 and all of it at 21:9. In A0G (`warp 16/0`) a wall beside the door was missing at 21:9. 4:3 with the draw distance off
was right.

## Cause

`GroundFootprint` opens the view triangle its area's prepass cast. It read and wrote the corners as s32 x, z, but A0A and
A0G to A0J store them as s16 at +0 and +2, so it opened a triangle of garbage. v0.3.0 to v0.3.3 hold the same code.

## Fix

`GroundFootprint::Area::narrowCorners` names the areas whose corners are s16.

## Evidence

Hidden on the Ally (Linux, RADV), 150 frames after the entry, before and after: `scratch/ground-0175/boss169.jpg` (16:9)
and `boss.jpg` (21:9; top after, bottom before; A0A, A0G to A0J). A0H to A0J look the same in both at their entries. The fights
themselves were not played.

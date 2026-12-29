---
id: 0183
title: Better lava
status: planned
created: 2026-12-25
---

# 0183 — Better lava

User idea, 2026-12-25, with a picture of the Pipe Area: the red clouds under the pipes look like a blurred cloud picture rather than lava; an
option could redraw them, as was done for the water (0075) and the fire (0077).

Asked for again on 2026-12-29. It joins the Reimagined preset (psxport plan 0311) and follows the mine's defects (0195).

## What it is

It is lava. A01's `LavaFloor` (`game/render/lava_floor.cpp`, guest FUN_801311FC) draws 59 swaying points as 44 four-sided cells, all with
one 64x64 picture that `SceneryWalk` changes every few frames, eight pictures in all. Scaled up it is a soft red blur with nothing that
says molten rock, and it does not light what stands over it. A0A's arena has lava of its own.

## Design

- "Better lava" in the options beside Better water and Better fire; off gives the original picture.
- A material on `LavaFloor`'s own cells: dark crust plates that drift slowly, bright cracks from orange to yellow between them,
  crust that breaks and closes, computed on the surface and not from the 64x64 picture. The colours follow the original's red.
- The swaying points keep their motion, so the surface still heaves; it moves on in-betweens as the water does.
- A soft heat glow near the surface, and red light from below on the pipes, if it stays readable.
- The lava pillars and fire (0077) rise from it: their foot must match its colours.
- The arena A0A takes the same material on its own floor cells; which cells are lava there is still to be read.

## Findings, 2026-12-25 (nothing built yet)

Put off on 2026-12-25: broken play comes first.

- `SurfaceShade` as better water uses it fits badly: it needs a texel, and its `SurfaceScene` is one a record. A `LavaShade`
  entry in psxport beside `FlameShade`, with a shader variant of its own, is self-contained: per triangle the 3x3 map from the
  screen to the pattern's plane (exact, no camera in the op's 28 words), the time and the colours. It needs a new gpu state
  layout number, as `FlameShade` had.
- The guest re-rolls and steps the sway on every draw, under the pause menu and in a replay too, so an in-between shows the
  next tick's points whole. The option should place its own points: the guest's angle less what it turned while a page held the
  game (`kPageGate`), and in a replay the last draw's angle plus the share of the step. Guest memory keeps the guest's values.
- `PlayClock` gives the time that stands still under the pause menu. The corner-shade mask fades the rim to black: keep it.
- Cells near the eye need `ViewClip::visible`; draw them as host packets after the closing texture window, in the farthest
  bucket, so what is drawn over the lava stays over it.

## Done when

Seen in A01 from the pipes and in A0A, at 4:3 and 16:9, moving and in the pause menu, with the option on and off, and its cost measured.

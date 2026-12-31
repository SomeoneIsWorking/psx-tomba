---
id: 0183
title: Better lava
status: in-progress
created: 2026-12-25
---

# 0183 — Better lava

User idea, 2026-12-25, with a picture of the Pipe Area: the lava under the pipes is a blurred picture; an option could redraw it, as was
done for the water (0075) and the fire (0077).

Asked for again on 2026-12-29. It joins the Reimagined preset (psxport plan 0311) and follows the mine's defects (0195). Asked for again on 2026-12-31, and started. The user
set the goal the same day: similar to the original lava, in higher detail; no other kind of lava.

## What it is

It is lava. A01's `LavaFloor` (`game/render/lava_floor.cpp`, guest FUN_801311FC) draws 59 swaying points as 44 four-sided cells, all with
one 64x64 picture that `SceneryWalk` changes every few frames, eight pictures in all. Scaled up, its texels
are large and soft. A0A's arena has lava of its own, with its own pictures.

## Design

- "Better lava" in the options beside Better water and Better fire; off gives the original picture.
- The original's own pictures are the only reference: same colours, brightness, size of shapes and pace of change. At a glance it is the
  same lava, only finer: detail at the screen's own resolution, no large texels, no visible repeat of the 64x64 tile, and motion on every
  presented picture instead of a new tile every third tick. No crust plates, no bright cracks. A glow, if any, is faint and dark red.
- A material on `LavaFloor`'s own cells, computed on the surface; its colours come from the tile's own CLUT.
- The swaying points keep their motion, so the surface still heaves; it moves on in-betweens as the water does.
- The arena A0A takes the same treatment from its own pictures; which cells are lava there is still to be read.

The user saw the first build on 2026-12-31 and saw no difference: a faithful copy is no improvement. The design since:

- Keep the original's layout, scale, dark reds and scroll, and make it better at normal playing size, without zooming in: known at once as
  the new one, and still the same lava.
- Cooler skin with a rough, torn edge lies on brighter melt. Fine glowing creases lead from the skin into the melt. The hottest cores go a
  little past pure red. No large flat plates, no net of yellow cracks.
- Two strengths, Soft and Strong, until the user picks one.
- Red light from the lava on the pipes and rock near it: not tried.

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

## Built, 2026-12-31: A01

- The floor's cells form one grid whose neighbours meet on the same corner of the picture, so a vertex's grid place is its place on one
  pattern, a cell to a tile. `BetterLava` draws the grid in the guest's own slot, its cells as empty packets.
- Measured on the eight pictures: sixteen even steps of red (8 to 248), most of the shapes one to four to a tile, each next picture about
  0.7 like the one before, no drift but the row a draw the guest scrolls. The shade's sizes, strengths, pace and share of each brightness
  were fitted to these numbers.
- Time is counted in whole ticks and a share, in fixed point in the shader, so it does not coarsen in a long session.

- The look is psxport's `lava.glsl`. The eight pictures change fully in about a third of a second. With clear edges that flickers, so the
  shapes change about a third as fast and the surface scrolls at the guest's pace.

Left: the choice of strength, A0A, the cost, the rest of "Done when", README and state rows.

## Done when

Seen in A01 from the pipes and in A0A, at 4:3 and 16:9, moving and in the pause menu, with the option on and off, and its cost measured.

## Seen in the game, 2026-12-31

Soft and Strong built (psxport `lava-shade` 93db1717) and filmed in A01 at entries 12, 3 and 5 from one saved moment each, 16:9 at 60 pictures a second.
Both are plainly unlike the original at playing size. Strong's rock no longer streaks and its average red is near the original's. The shapes change
quickly for molten rock. The look waits for the user's choice; then the arena, the cost and the merge.

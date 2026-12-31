---
id: 0200
title: The mine trembles while Tomba stands, and slows down
status: resolved
created: 2026-12-31
---

# 0200: The mine trembles while Tomba stands, and slows down

Two in-game reports of the user on 2026-12-31 (b408908e+psxport-57877f14, Fedora): the walkway's railing vibrates, and the picture rate
drops while moving there, with Better lava on or off.

## Trembling: fixed

The follow camera closes 1/32 of the way to its place a tick (`LookAngleBuilder::yawDistAccumulate`). Its last units take seconds, and the
view is built from whole units, so every fourth tick or so the whole view hops, most of all what stands near it. With Steady 3D the eye rests
once it is within 24 units. Vanilla keeps the console's crawl. From the report's state only Tomba's breathing still changes.

## Slowdown: fixed

70 and 88% of the polygons of the two reported frames were the round chain links (0071). Each quad was a depth group of its own, drawn in two
pipelines. They now draw as `DepthOrder::Solid` (psxport): an ordinary depth test and write, one draw a run. Links under 0.8 native pixels of
wire have three sides and two pieces an end.

From the report's state at 2560x1440: 1535 to 339 draws a picture, record draw 4.6 to 3.4 ms, 151 to 143 Minsn a logic frame.

The presents of both reports came 8 and 25 ms apart in turn instead of 16.7. psxport read the whole picture memory back from the GPU in every
logic frame since HD texture packs came in (psxport 0348, fixed in d8a3dbc0; in v0.4.6). From the report's state there is no read-back left, and
a logic frame takes 127 Minsn instead of 143, its present part 71 instead of 86. The even pacing itself has not been measured on a shown window.

---
id: 0196
title: A bamboo post passes over the picture on the way into the room 8/13
status: open
created: 2026-12-29
---

# 0196 — A bamboo post passes over the picture on the way into the room 8/13

At `warp 8/13`, 16:9, the camera moves in past a row of bamboo posts while the picture fades in. For about 10 frames one
post beside Tomba covers the left third of the picture as a flat, plain shape. 4:3 does not show it: the console drops
its polygons, which reach beside the eye, and the wide picture cuts and draws them (`ClippedGround`, 0193).

`ClippedGround::coversPlayer` keeps the posts in front of Tomba dropped; this one never covers him. Keeping a list
dropped once it has covered him was tried and changes nothing.

Untried: the largest share of the picture a cut piece of a model may take. The railing at 1/2 has to stay, which fills the
lower right from 64% of the width on.

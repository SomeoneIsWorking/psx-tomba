---
id: 0174
title: Dark wedges at the edges of the picture during the mine cart ride
status: open
created: 2026-12-24
---

# 0174 — Dark wedges at the edges of the picture during the mine cart ride

Found while fixing 0173. On the ride (`warp 3/0`) dark wedges show for a few frames where the tunnel passes close to
the camera: the bottom corners at 0'02"13 to 0'02"20, the lower right at 1'01" and 1'22", strips beside the steep drop
at 2'06", and a hole under the cart. 4:3 with the draw distance off shows the same at 0'02" and 2'06", smaller
(`scratch/trolley-0173/edge-wedge.jpg`, `edge-drop-43.jpg`), so the game does it; the wide picture shows more of it.

The cells are not missing: projecting the listed cells offline puts ground in the wedges. Likely, not proven per
polygon, it is the ground's near limit: pieces whose farthest corner is nearer than about 900 units (`0x384`) are
dropped, and near ones fade to black. Look in `game/render/subdivided_ground.cpp`: `pathOf`, `projectSubdivided`,
`splitOnScreen`.

Still there after plan 0175, which lists every cell: at 0'01"73 to 0'02"33, at 16:9 and 21:9
(`scratch/ground-0175/wedge.jpg`).

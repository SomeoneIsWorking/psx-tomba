---
id: 0174
title: Dark wedges at the edges of the picture during the mine cart ride
status: resolved
created: 2026-12-24
---

# 0174 — Dark wedges at the edges of the picture during the mine cart ride

Found while fixing 0173. On the ride (`warp 3/0`) dark wedges show for a few frames where the tunnel passes close to
the camera: the bottom corners at 0'02"13 to 0'02"20, the lower right at 1'01" and 1'22", strips beside the steep drop
at 2'06", and a hole under the cart. 4:3 with the draw distance off shows the same at 0'02" and 2'06", smaller
(`scratch/trolley-0173/edge-wedge.jpg`, `edge-drop-43.jpg`), so the game does it; the wide picture shows more of it.

Cause: the walls beside the track are GT3 records of 0x80110094. Such a triangle reaches from in front of the camera to
beside or behind it, the GTE flags an error for the corner that has no projection, and the retail emitter drops the
whole triangle. A run that logged each dropped record puts these triangles exactly over the wedges (records 801BDE20,
801B9BFC, 801BDEE8, 801BE2F0 at 0'01"40 to 0'02"20). The ground's near limit (`0x384`), suspected first, is not it: without
the limit the pictures are the same.

Fixed: where the picture is wider than 4:3, the part of such a triangle in view is cut out and drawn
(`SubdividedGround::linkErroredTriangle`, the cut the ground's GT4 records already had), at 16:9 and 21:9
(`scratch/ground-0175/wedge-fixed.jpg`). 4:3 keeps retail's wedges, as it keeps the rest of retail's picture.

What stays, as in retail: the dark hole under the cart is the track's own blackening of anything nearer than 0x514
units.

Looked at again 2026-12-29 at 16:9 and 4:3, from 0'01"20 to 0'03"70: the walls reach both edges at 16:9 where 4:3 shows
black strips. A dark triangle at the lower right stays for a moment at 0'01"53, as in 4:3.

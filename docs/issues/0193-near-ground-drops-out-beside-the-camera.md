---
id: 0193
title: Large pieces of ground drop out beside the camera
status: resolved
created: 2026-12-29
---

# 0193 — Large pieces of ground drop out beside the camera

Found by the room scan of 2026-12-29 at 16:9: at `warp 0/6` a third of the grass in front of Tomba is there in one
picture and gone in the next two, with the water below showing through, while the camera settles.

Cause: the ground emitters drop a whole record when the GTE flags an error for one of its corners, as for one beside
or behind the camera. Near ground is made of large polygons, so one corner past the camera opens a large hole. The
console does this too; the wide picture shows the columns where it happens most. Issue 0174 cured it for the mine cart
ride alone.

Fix: where the picture is wider than 4:3, the part of such a record in view is cut out and drawn (`ClippedGround`), in
A00, A02, A07 and A0L through their own emitter and in SOP, A04, A05's fogged area, A06, A0B, A0C and A0G to A0J
through the shared list walk. It is sorted at its farthest point, so it covers only what lies past all of it. 4:3 keeps
retail's picture. An opaque cut piece is a quarter native pixel larger all round, which hides the hairline its cut edge left against its whole neighbour.

Not covered: lists whose colours are worked out by the emitter (areas lit by a lamp, A01, A0K), A05's plain list (the
guest's own code draws it), A08, and the lists with moving textures (A0A, A0D, A0E, A0F).

Seen 2026-12-29 (Ally, hidden, 1080p sink, in-betweens on): at 0/6 the grass stays whole in every sampled picture of the settling camera and no line
shows between a cut piece and its neighbour. 36 places in thirteen areas, at rest and walking right, show no new piece in front of
anything and no warning.

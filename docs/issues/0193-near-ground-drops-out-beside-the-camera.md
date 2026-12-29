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

First fix (6df42f86): where the picture is wider than 4:3, the part of such a record in view is cut out and drawn
(`ClippedGround`), in A00, A02, A07 and A0L through their own emitter and in SOP, A04, A05's fogged area, A06, A0B, A0C
and A0G to A0J through the shared list walk. It is sorted at its farthest point, so it covers only what lies past all of
it. 4:3 keeps retail's picture. An opaque cut piece is a quarter native pixel larger all round, which hides the hairline
its cut edge left against its whole neighbour.

Seen with it 2026-12-29 (Ally, hidden, 1080p sink, in-betweens on): at 0/6 the grass stays whole in every sampled picture
of the settling camera and no line shows between a cut piece and its neighbour. 36 places in thirteen areas, at rest and
walking right, show no new piece in front of anything and no warning.

## The rest (2026-12-29)

At `warp 1/2` the railing nearest the camera ended in a straight, nearly vertical cut that moved with the camera: the cut
kept only what lies past half the projection distance, the nearest the GTE projects, and a railing along the view reaches
nearer.

Fixed:
- The cut covers every list the ground and the models share an emitter for: lamp-lit areas, A01, A0K, A08, A05's plain
  ground, A04's thawed ground, the lists with moving textures (A0A, A0D, A0E, A0F), and models. Each piece is finished
  (light, cue, scroll, sway, hides) as its emitter finishes a whole record.
- It reaches to a thirty-second of the projection distance (`ViewClip::kHostNearest`); host packets carry float places
  and need no GTE limit. A piece is filed under the draw that dropped it, so it takes part in an area's per-pixel depth
  (0195).
- A list whose dropped records would cover Tomba stays dropped (`ClippedGround::coversPlayer`): the camera is passing
  through that model. Without this, bamboo posts filled the whole picture for about 16 frames on the way into 8/13.

Seen (hidden, 1080p sink, in-betweens on): before the last point was added, the railing at 1/2 was whole over 80 presents
and 46 places at rest showed no wrong piece and no warning. With it, the arrivals at 1/2 and 0/6 are whole, and at 8/13
Tomba and the room stay in view, as in 4:3.

Left at 8/13: for about 10 frames of the arrival's fade one post beside Tomba still passes over the left third of the
picture, where 4:3 drops it.

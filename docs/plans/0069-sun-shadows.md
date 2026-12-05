---
id: 0069
title: Real shadows from the sun
status: done
created: 2026-12-02
---

# 0069 — Real shadows from the sun

User, 2026-12-02 (Fedora): "Can you make sun and clouds and real shadows?" The sun and clouds are plan 0061's sky;
this plan is the shadows.

## Design

Under a setting (default off), the field's 3D geometry casts shadows from plan 0061's sun onto itself: Tomba, the
characters, buildings, trees and the windmill darken the ground, walls and water they shade, moving with them.

- **Casters and receivers from the record.** Each recorded polygon's vertices carry their screen place and view depth
  (`GtePlace`, psxport `docs/presentation.md` Depth), which give their view-space positions under the frame's camera.
  The record path renders those into a depth map from the sun and shades receivers against it, in psxport's renderer
  as a title-neutral pass the title switches on with its sun direction.
- **Which draws.** Draw sites say what casts and what receives; the backdrop, the sky, UI, sprites and the game's
  own blob shadows (which the setting hides where a real shadow replaces them) do not cast.
- **Off screen.** Geometry the guest does not draw this frame casts nothing; the plan records where that shows and
  widens what is drawn for the shadow pass where it matters.
- **Interpolation.** The pass runs on every present, replayed in-betweens included, so shadows move at 60 fps.

## Proof

At the windmill and the start beach, 4:3 and 16:9, on and off: shadows fall away from the sun, follow Tomba and the
windmill's sails across consecutive presents, and nothing else in the frame changes; off is unchanged. Cost counted
against the off run (`perf-units`).
## Casters decided (2026-12-02)

Asked whether casters come from the geometry the camera already drew (cheap, but back faces and off-screen objects
are culled for the camera, so a shadow changes shape as the camera turns and an object just off screen casts nothing)
or from a second draw for the light, the user chose the second draw only ("B only", Fedora). So each present also
re-runs the title's draw section in the replay sandbox with the camera inputs set to a camera at the light, looking
along it at the field around the camera's view: the guest's own culls then keep what the light sees, and that run's
polygons, at their places and view depth from the light, are the shadow map's depth. Receivers look a pixel's view
position up in it through the two cameras. Casters are never taken from the camera's draw.

## Built (2026-12-02)

psxport's shadow pass (`docs/presentation.md` Shadows) with `SunShadows` aiming it, under the `sun_shadows` setting
(default off), in area 0 with `sea_and_sky` on.

- **Light camera.** Each light draw puts the camera's eye at the target plus the sun direction times three
  eye-to-target distances, writes it into the 16.16 eye words and re-runs the look-at (`redraw.run`). It then reads
  the view matrix, translation, H and the screen offset the draw uses. The light camera follows the camera every
  tick, so the shadowed field is the one in view; the map is drawn along its axis with parallel rays on a world-fixed
  grid (6144 world units across half the map), so a still shadow stays put (issue 0092).
- **Look.** The sun stands 60 degrees up over the sea, above the field camera's view, so shadows fall short and
  close under what casts them.
  Strength 0.45. The game's blob shadow (`DropShadow`, FUN_8002AB5C) is not drawn while the pass is on. The sea and
  sky stay out of the light draw.
- **Proof.** At the seaside start at 8x (ires 0, fps60, 3840x2160): the boat, the fences and Tomba cast shadows,
  with no shimmer across 8 consecutive presents. Off is byte-identical to the shipped build over two runs, and Spyro is
  byte-identical too.
- **Cost.** Replay CPU p50 21.8 to 40.9 Minsn per logic frame, whole frame +17%. GPU: one more render pass per
  present.
- **Not covered.** Only area 0, the area the sun belongs to. The windmill check (the proof above) is still to be
  run.


## User direction (2026-12-03)

User, 2026-12-03 (device not named): "You can also put the Sun higher up, we don't need to see the sun, it can be like
more above and it can be the light source for the town that determines the shadows".

So: the seaside sun (`kSeasideSun`, shared by plan 0061's sky and this plan's shadows) moves high overhead, out of the
field camera's view, and stays the one light the town's shadows are cast from.

Built (2026-12-03): `kSeasideSun` keeps its bearing and rises to 60 degrees. At the seaside start and in the town
(`warp 0/0`), ires 0, fps60, 3840x2160: no sun disc in the sky, and Tomba, the sign and the house cast short shadows
under themselves.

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

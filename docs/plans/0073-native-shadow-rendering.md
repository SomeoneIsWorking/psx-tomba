---
id: 0073
title: Native shadow rendering
status: done
created: 2026-12-03
---

# 0073 — Native shadow rendering

User, 2026-12-03, Fedora: "I think you can make a more efficient renderer, in zelda3d-revamps, we added native
rendering to render grass more efficiently for example also coupled with some rendering tricks, you can do the same
thing with shadows, we don't have to be limited by PSX for anything".

The sun shadows (plan 0069) are drawn by the host renderer the cheapest way it can, not the way the PSX would, with
whatever rendering tricks keep them cheap (z3d-mods' lawn grass, `f2f9e77`, is the model: the app's renderer draws it
directly). Measured on both sides with psxport plan 0218.

## Design (2026-12-03)

The light draw (plan 0069) reruns the field's draw section once more per present: in the town it costs 92 of the
frame's 369 Minsn per logic frame, against a shadow map the GPU draws in 0.04 ms. So the casters stop coming from a
guest draw and go to the GPU as meshes that stay there:

- **The world, once per area.** The area's ground map (`g_GroundMap`, every cell's slot of GT3/GT4 records in world
  space) is one mesh, built when the area's map changes and uploaded once. It casts whether or not the camera draws
  its cells this frame.
- **Objects from their matrices.** Each render record the draw dispatches (`Render_cmdListDispatch`) places its
  geometry block (model space, uploaded once per block) at the record's world rotation and position. The real draw
  and each replayed in-between place their own, so the shadows move with the interpolated pose. An object the camera
  cull drops casts nothing; such objects also stop simulating (`obj+1`).
- **The light, natively.** The sun's camera is built from the sun's direction (rows across the sun, Y down, and along
  it) at the same eye the look-at was given (the target plus the sun times three camera distances), so depths and the
  1.2% bias read as before. No guest code runs for shadows.
- **Not cast.** Semi-transparent records; host producers (sea, sky); sprites. The rope bridge and gems are drawn by
  their own emitters and cast nothing yet.

psxport's shadow scene gains placed meshes (`ShadowMesh`, `ShadowPlacement`); its map keeps each mesh resident and
draws one placement per draw. Spyro (plan 0258) still uses the light draw; it moves to placed meshes next, and the light
draw is then removed.

## Built (2026-12-03)

As designed: psxport placed meshes (`docs/presentation.md` Shadows), `SunShadows` and `ShadowCasters`. In the town
(`scratch/i0092/stops/s2.state`, walking right, ires 0, fps60, 3840x2160), on against off: the house shades the path,
the windmill's frame the grass, and Tomba's shadow stays at his feet over eight consecutive presents, in-betweens
included. Whole frame 293.6 Minsn per logic frame off, 297.8 on (+1.4%; the light draw cost 277 to 369); the replay
phase is unchanged. GPU: the map 0.013 ms a present, the record draw 1.48 to 1.54 ms.

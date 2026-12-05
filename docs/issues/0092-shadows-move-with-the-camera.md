---
id: 0092
title: Shadows move with the camera
status: resolved
created: 2026-12-02
---

# 0092 — Shadows move with the camera

User, 2026-12-02, Ally (report `20261202-141329`, pad frame 8585): the same shadow problem as in Spyro, shadows
moving with the camera.

The same defect as psx-spyro 0258–0260 (2026-12-02: a tree's shadow moves as Spyro moves).

## Investigation (2026-12-03)

Reproduced at the seaside start (`warp 0/0`, `sea_and_sky` and `sun_shadows` on): states saved before and after a
20-frame walk right (`scratch/i0092/stops/s0.state`, `s2.state`), each booted with shadows on and off and stepped 20
frames with no input, the difference marking the shadowed pixels (`scratch/i0092/stops/door.png`). The sunlit stripes
on the path in front of the hut shift about 200 px right relative to the door between the two states: a still
shadow moves as Tomba walks.

Ruled out: the light's perspective. `SunShadows::aim` puts the light's eye at 3x the camera distance along the sun,
following the camera's target, so a perspective light swings shadows as it follows; an orthographic map along the sun,
anchored to world space and snapped to whole texels, gave the same shift. Reverted.

Next: what the light draw's casters are drawn through. A caster whose matrix the logic built from the player's camera
before the draw section (rather than from the camera inputs the aim writes) is drawn from the camera, not the light,
and its shadow follows the camera; find which of the striping casters do, by owner, in the light draw.

## Cause (2026-12-03)

The shadow map was drawn in perspective from the light's camera, and `SunShadows::aim` stands that camera three camera
distances out along the sun from wherever the field camera looks. The light was a near point light that followed
Tomba, so a still caster's shadow swung as the camera moved, far more under the old 4-degree sun, whose shadows were
long. The casters themselves are right: from two camera states 372 units apart, the light draw's ground casters lie
within 3 units of the ground map's corners, and the static casters of the two draws coincide. The receivers lie
within about a native pixel of the ground corners.

The earlier note that an orthographic map gave the same shift is withdrawn: those comparisons booted each run with a
few unpaced seconds before the pause, so the runs reached different frames, and the windmill's blades sweep the path
in front of the hut.

## Fixed (2026-12-03)

psxport's `RecordShadowMap` now draws the map along the light camera's view axis with parallel rays, on a texel grid
fixed to the world (`ShadowLight::reach`; Tomba 6144 world units across half the map). Where the light's camera stands
only picks the casters.

- **Still shadows stay still.** The two camera states' static casters (1268 triangles, Tomba dropped) shading the
  1110 static ground points both scenes draw: under the old map 39 points changed shadow between the states, under
  the new one none.
- **In play.** Walking right past the hut from `scratch/i0092/stops/s0.state` (ires 0, fps60, 3840x2160), the back
  fence's shadow on the step below it keeps its place beside the fence in all six presents
  (`scratch/i0092/walk_fix/left.png`); with shadows on and off the hut, its sign and Tomba shade the path
  (`scratch/i0092/mask_new/sheet.png`).
- Spyro 1 at the Artisans start still casts (`psx-spyro` 0259).

## Resolution

psxport 8fe120d1 (parallel-ray map on a world-fixed grid) and c2076764 (`ShadowLight::reach`): still shadows stay put as the camera moves.

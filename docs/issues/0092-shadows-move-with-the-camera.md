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

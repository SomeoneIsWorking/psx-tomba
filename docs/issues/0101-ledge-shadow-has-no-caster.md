---
id: 0101
title: Ledge shadow has no caster
status: resolved
created: 2026-12-03
---

# 0101 — Ledge shadow has no caster

User, 2026-12-03 (device not named), circling the dark band across the ledge's grass behind Tomba in the seaside
before/after sheet of plan 0069 (the low-sun frame): nothing visible casts this shadow; it makes no sense.

Observed: with sun shadows on at the seaside start, a broad dark band lies across the ledge's grass with nothing in
view above it to cast it. Expected: every shadow on the ground belongs to something visible that stands between it
and the sun.

## Cause

Nothing standing on the ledge cast it: the ground shadowed itself. `kSeasideSun` then stood about 4 degrees above
the horizon, so every slope that tilts away from the sea by more than that, and much of the flat grass at that grazing
angle, fell behind the terrain in the light's depth map. The darkening map (shadows-off frame minus shadows-on frame,
x4) covered almost the whole ledge, with lit streaks only where slopes faced the sea (`scratch/i0101/proof.png`, top
row).

## Fixed (2026-12-03)

cb7cb8ad raised the sun to 60 degrees (plan 0069). From the report 142045 state at ires 0, fps60, 3840x2160, the
shadow pass now darkens only under the fences, the boat, Tomba and the tree; the open ledge is not darkened
(`scratch/i0101/proof.png`, bottom row). The darker patches still on the grass are the game's own vertex shading:
they are in the shadows-off frame too.

## Resolution

cb7cb8ad: `kSeasideSun` rises to 60 degrees, so the ground no longer shadows itself; the band was terrain self-shadowing under the 4-degree sun.

---
id: 0083
title: A gem is drawn behind a wall
status: resolved
created: 2026-12-01
---

# 0083 — A gem is drawn behind a wall

Status: fixed 2026-12-01 (reported 2026-11-29, Ally). Owner: `Render::billboardEmit` (game/render/perobj_billboard.cpp).

## Reported
A gem draws behind a wall, reported by the user — marked x 77–90 % and 88–98 %, y 38–63 %, the right margin of the cliff by the
waterfall. Report `~/.config/tomba2/bug-reports/20261129-103812-gem-rendering-behind-wall` (copied from the Ally; pad frame 17906).

## Cause (2026-12-01)
Retail's own sort. In the report's draw list the gem is draw 673 (an FT4 from the billboard composer FUN_8003C2D4,
OT bucket 1210) and the rock face over it is draws 649/650 (A00 world mesh, site 0x801401B8, bucket 1226). The rock's
vertices lie at 5094-5718 view units and its surface over the gem at about 5300, nearer than the gem (bucket 1210,
about 5340), but its average depth sorts it farther, so the gem draws over it. Both buckets come from the guest's own
code (the world mesh runs in A00, the composer is a byte-exact transcription), so the original shows the gem
through the rock too.

## Fix (2026-12-01)
The A00 entity loop was already marked `Polygon`; the gem's packet carried no depth because `Render::billboardEmit`
copied its projected corners into the packet as plain words. It now stores each corner with its projection's place
(`EmitMemory::storeVertex`, depth less the node's bucket bias at four view units a step), and
`Render::markBillboardDepth` marks FUN_8003C8F4 and its four composes `Polygon` with the ground's 8-unit bin. At the
report's state (present 7) the gem in the alcove is hidden behind the rock with depth on and shows with
`PSXPORT_DEPTH=0` (`scratch/repro/c0083on/cmp.png`); the pineapple, feather, chest, apples and orange gems in the
frame still draw.

## Decision
User, 2026-12-01 (Fedora session): per-pixel depth is approved — build native depth for Tomba 2.

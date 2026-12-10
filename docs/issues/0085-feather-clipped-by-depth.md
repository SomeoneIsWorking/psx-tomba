---
id: 0085
title: The feather in the waterfall alcove is cut off by depth
status: resolved
created: 2026-12-01
---

# 0085 — The feather in the waterfall alcove is cut off by depth

Status: fixed 2026-12-01 (reported 2026-12-01, Fedora session, from the 0083 comparison). Owner: `Render::billboardEmit` depth (game/render/perobj_billboard.cpp).

## Reported
User, 2026-12-01, on the 0083 fix's before/after crop (`scratch/repro/c0083on/cmp.png`, report
`~/.config/tomba2/bug-reports/20261129-103812-gem-rendering-behind-wall`, present 7): the feather is now only partly visible,
expected from the fix but still to be fixed.

## Cause
The feather is billboard instance draw 944 of node 0x800EDEB0, at view depth 5634, drawn from the composer FUN_8003C464.
The alcove floor quad drawn before it (A00 entity loop, bucket 1230) lies about 50 view units nearer under the
feather's lower half, because the camera-facing quad dips below the floor it stands on. `Render::billboardEmit` placed
every corner at the centre's depth, so per-pixel depth cut the quill away.

## Fix (2026-12-01)
`frontFace` in `Render::billboardEmit` places each corner at the billboard's front, half its view width nearer than its
centre, as a round thing as deep as it is wide. That moves the feather about 72 units nearer, so it stands in front of
the floor. The 0083 gem lies about 150 units behind its rock and moves only 69, so it stays hidden. At the report's state,
presents 7 and 12: the feather is whole and matches `PSXPORT_DEPTH=0`, and the gem stays hidden
(`scratch/repro/c0085on/zoom.png`, `cmp.png`).

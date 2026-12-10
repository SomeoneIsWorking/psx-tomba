---
id: 0080
title: An object at the left margin is culled
status: resolved
created: 2026-12-01
---

# 0080 — An object at the left margin is culled

Status: fixed (reported 2026-11-27, Fedora). Owner: `game/render/cull.cpp` `Cull::wideConeThreshold`.

## Reported
An object is culled here, reported by the user — the village path, 16:9, marked x 0–10 %, y 51–77 %. Report
`~/.config/tomba2/bug-reports/20261127-124856-object-here-is-culled` (build eb759056+psxport-7f67239d, pad frame 3915).

## Reproduction (2026-12-01, HEAD psxport 5a174cdb)
The report's `state.bin` at 16:9 (`aspect=3`, 3840x2160 sink) draws the reported frame: the left margin shows only
the stream's water. Loaded paused, with the pad held left and two frames stepped per shot, the camera pans left
and a dark hut doorway and a palm trunk appear in the left margin only at the third and fourth shots, the
doorway first as a fragment cut off at a vertical edge. Objects that belong in the 16:9 margin are left out until
they come nearer the 4:3 frame.

## Cause
`Cull::wideConeThreshold` grew the guest cone's tangent by the frustum's half-diagonal ratio (1.22 at 16:9), short of
the half-width ratio (1.33) that moves the side edge. The palm (render node 0x800F06D8, the "other" class, guest
threshold 872) scored q = 798..813 while its trunk sat in the margin, under the widened threshold of about 816, so
`Render::renderWalk` skipped it; it came back at q 829.

## Fix (2026-12-01)
The tangent grows by `(160 + margin) / 160`, the side edge's ratio (threshold about 792 for the class at 16:9).
At the report's state, 16:9, the palm trunk is drawn in the marked left margin; before the change it was missing
(`scratch/repro/c0080base` vs `c0080fix2`, present 8). 4:3 is untouched (margin 0 returns the guest threshold).

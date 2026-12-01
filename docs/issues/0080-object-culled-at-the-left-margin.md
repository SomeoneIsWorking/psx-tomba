# 0080 — An object at the left margin is culled

Status: open (reported 2026-11-27, Fedora). Owner: not yet traced.

## Reported
"object here is culled" — the village path, 16:9, marked x 0–10 %, y 51–77 %. Report
`~/.config/tomba2/bug-reports/20261127-124856-object-here-is-culled` (build eb759056+psxport-7f67239d, pad frame 3915).

## Reproduction (2026-12-01, HEAD psxport 5a174cdb)
The report's `state.bin` at 16:9 (`aspect=3`, 3840x2160 sink) draws the reported frame: the left margin shows only
the stream's water. Loaded paused, with the pad held left and two frames stepped per shot, the camera pans left
and a dark hut doorway and a palm trunk appear in the left margin only at the third and fourth shots, the
doorway first as a fragment cut off at a vertical edge. Objects that belong in the 16:9 margin are left out until
they come nearer the 4:3 frame.

## Next
Find the owner that drops the doorway and trunk: the per-object cull (`Cull`, widened with the canvas) or a
per-primitive screen test (`horizontal_cull`, the 320-wide corner test). The draw list of a frame with the doorway
visible names it; a feedback report filed while paused writes no capture, so take it from a running frame.

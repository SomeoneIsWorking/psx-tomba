---
id: 0086
title: 1px overlap on the HP circle
status: resolved
created: 2026-12-02
---

# 0086 — 1px overlap on the HP circle

User, 2026-12-02 (Fedora), on a 16:9 capture of A00 by the windmill (ires 8x, 4K sink), circling the vertical line
down the middle of the vitality (HP) circle at the top left: "there is a 1px overlap on the HP circle, can you fix it?"

Observed: a one-pixel line where the circle's left (blue) and right (red) halves meet. Expected: the halves meet
without a line, as on the console.

Cause: the gauge drawer `FUN_80025934` draws the ring and the disc as a left half and its u-mirrored right half, and
the mirrored half starts on the left half's last column (31), so that column is blended twice; the console shows it
too (tomba2-decomp `docs/notes/vitality-gauge.md`). Fixed 2026-12-02 in `VitalityGauge::finish`: each mirrored
semi-transparent half is replaced to start one column right without its first texel. Shown on
`scratch/repro/s61sea/shore_town.state` at 16:9, ires 1: column 31 now equals its neighbours (disc (24, 115, 99),
ring (41, 66, 173); before (8, 123, 49) and (16, 33, 156)), `scratch/repro/hp86/gauge_off_on.png` left.

The port named `FUN_80025934` the piece tally and `FUN_80025744` the life gauge; they are the vitality gauge and the
foot gauge.

## Resolution

41b959a2: `VitalityGauge::finish` draws each mirrored half from the column after its partner's last, dropping the shared texel.

---
id: 0152
title: The better-fire pillar has the wrong shape
status: resolved
created: 2026-12-22
---

# 0152 — The better-fire pillar has the wrong shape

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-210743`, `20261220-211032`. Each folder holds the state.

The tall fire pillar over the lava looks good, but it is a narrow-topped cone; it should follow the original pillar's
shape. The flame on the pedestal in the second report was liked and stays as it is.

## Resolved 2026-12-22

`flameHeat` tapers every flame to a point; the pillar's cell (effect kind 0x202, sub-kind 2) is an egg that keeps its
width most of the way up. The pillar is now a `FlameShade::kPlume`, fitted to the sheet's cells. The pedestal's flame is
sub-kind 1 and keeps its shape.

Shown at `20261220-210743`: the pillar covers the original's outline, rounded at its foot and torn at its top. After
over better fire off: `scratch/fire22/m743.jpg`; the pedestal at `20261220-211032`, before over after: `m1032.jpg`.

---
id: 0144
title: The distant village is still drawn in pieces
status: resolved
created: 2026-12-22
---

# 0144 — The distant village is still drawn in pieces

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154437`. Each folder holds the state.

From the hill by the big trees, the far shore shows a hanging bridge, a crank and gems with little or none of the town
they stand on. Follows issue 0089, which was thought to cover it.

## Cause

Two, both in A00's ground cells (`GroundFootprint`, `OverlayGroundGt3Gt4`). Retail's cell test (FUN_8013FAE0) names, per
view group, the cells to draw; from the hill it leaves the town out, though the increased draw distance keeps the
objects standing on it. And the town's models have faces only toward the places retail shows them from: from the hill
their backs are turned, so the winding test dropped the walls and the trees.

## Fix (2026-12-22)

With an increased draw distance every cell in reach is drawn, and a cell the view group leaves out is drawn from either
side. From the report's state the far shore shows its houses, trees, signs and nets whole. The stone house's foot stands
over the shallows there: the ground map holds no ground behind it (checked against the map's own records). All threads
p50 133.2 Minsn a logic frame in that view.

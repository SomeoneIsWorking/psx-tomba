---
id: 0099
title: HP segment gaps spread instead of running straight
status: resolved
created: 2026-12-02
---

# 0099 — HP segment gaps spread instead of running straight

User, 2026-12-02, Ally (report `20261202-142555`, pad frame 26685): "these hp segments have sperading gaps, not
straight gaps".

Marked: the vector HP ring (plan 0070), top left. The gaps between segments widen outward; expected an even width.

## Cause and fix
`VitalityGauge`'s `Painter::segment` (`game/ui/vitality_gauge.cpp`) left a fixed number of degrees at each boundary, so
a divider widened with the radius. Each segment's edges now run parallel to its boundary at a fixed half-width (the
old degrees at the segments' middle radius), so the dividers are straight bars. Shown at the report's state
(`scratch/i0099/hp_after.png`).

## Resolution

464e676d: `Painter::segment` draws dividers as bars of fixed half-width parallel to each boundary.

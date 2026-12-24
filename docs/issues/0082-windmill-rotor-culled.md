---
id: 0082
title: The windmill rotor is culled at the left margin
status: resolved
created: 2026-12-01
---

# 0082 — The windmill rotor is culled at the left margin

Status: fixed 2026-12-01 by the Draw Distance setting (0b46149f). Owner: `game/render/cull.cpp` `Cull::farLimit`.

## Reported
The windmill rotor is culled, reported by the user — marked x 1–7 %, y 44–71 %. Report `~/.config/tomba2/bug-reports/20261129-103738`.

## Cause
The windmill on the left tower is a crank object (placement record 41, handler 0x80129C00, gear and crank on the
tower's right face) and a separate rotor node, 0x800FC7D0 (type 3), whose axle and lattice sails come out of the
tower's sea side, into the marked strip. The object cull (FUN_8007712C, state 0, "other" class) drops type 3 at 6145
units; the rotor sits about 6900 from the camera, so retail culls it there (4:3 never shows that strip at this
framing).

## Fix
The Draw Distance setting scales the cull's far limits (by default doubling them; since 2026-12-24 Vanilla, Far or Farthest). At the report's state the
axle and sails draw from the first recomputed frame on; at 0 % they are gone again (`scratch/repro/c0082d/cmp.png`).
Walking left from the report's state (as the user suggested, 2026-12-01) leads down to the Windmill Shed, where the
same lattice sails turn in front of the camera and draw whole all the way in.

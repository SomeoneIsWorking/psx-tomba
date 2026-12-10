---
id: 0117
title: The pig's basket falls off the pump it was flung onto
status: resolved
created: 2026-12-05
resolved: 2026-12-10
---

# 0117 — The pig's basket falls off the pump it was flung onto

User, 2026-11-21, Fedora (feedback report `20261121-104431-this-is-not-supposed-to-be-here-a-pig-carries-th`, Tomba!): this item belongs to a pig, which carries it; disturbing the pig sends it flying upwards

Closed on 2026-11-26 as a duplicate of 0076, retail behaviour. Reopened 2026-12-10 with the user's correction, Ally:
hitting the pig flings the crab basket onto a pump as intended, but it can
then fall off the pump, perhaps because the pump unloads and the basket does not; retail likely does not do this, and
possibly it slides off instead.

## Cause

Neither unloading nor sliding: the basket fell while only the widescreen cone kept it, and in those frames it was in
no collision queue. After the throw (FUN_801168C4) the basket waits in FUN_80116CC4 at (14816, -3449, 8416) above
the wall pump. Each frame the cull keeps it, it falls unless the previous frame's collision pass set `+0x29`. That
pass is A00's per-frame handler `FUN_80113C5C`: it walks render queue C (the basket, type 5, kind 1 variant 1) and
pairs each entry with queue B's colliders in `FUN_80112A60`. The pump's cylinder (`CollisionResolve_cylinderResolve`)
puts the basket on its top at y -3389. The cull keeps an object the 4:3 cone misses but the wide canvas shows, so it
simulates, but since 0093 it joined its queue only at the draw (`Cull::appendWidened`), after the collision pass. So
in the margin the basket fell with nothing to land on. Retail culls it there and it stays put.

Traced from a state after a scripted hit (pig `+4` = 2, quest byte `0x800BF9E5` = 2 → 4), basket at 0x800F1D0C,
walking Tomba off the ledge toward the cliff: with the user's settings the basket is kept on frames 69-72 and falls 14
units with no landing. At 4:3 with no draw distance it is never kept on that walk and does not move. With the basket
set 6 units above the pump top, the build before the fix falls through it (y -3395 to -3341 over frames 67-75,
`+0x29` never set).

## Fix

`Cull` now splits the objects only the enhancements keep. An object only the wider cone keeps, within retail's far
limit, joins its queue before the area's collision pass (`Cull::appendInReach`, called at the top of
`Engine::modePerFrameDispatch`), after every object retail queues. So it simulates and collides as it would on a wider
retail screen. An object only the draw distance keeps still joins at the draw: past retail's reach it would pair with
colliders retail never pairs it with (0093's kind-6 ramp, which tests only z).

On those frames the basket is above the picture: the wide cone is the guest's round cone grown to the side edge, so it
also keeps objects just past the top and bottom. The user sees the result later, with the basket gone from the pump.

Shown from that state: the fixed build lands the basket on the pump top at y -3389 (`+0x29` = 1 at frame 69) and it
stays. Two runs give byte-identical traces and pictures. Evidence (main checkout):
`scratch/t2play/0117-basket-on-pump-before-after.txt`.

Still open, issue 0137: an object only the draw distance keeps simulates with no collision pass.

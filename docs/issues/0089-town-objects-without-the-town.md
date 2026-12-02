# 0089 — Distant town's objects drawn without the town

User, 2026-12-02, Ally (report `20261202-140946`, pad frame 5208): "town not loaded but its objects are".

Marked: from the cliff top, the town's barrels, signs, gems and a catapult float in the sky to the right; the ground
and buildings they stand on are not drawn.

## Cause

`Cull::farLimit` lengthened the object culls' far limits by the draw distance, but A00's ground gather
(FUN_8013F4DC) still drew only retail's view triangle and only the cells whose visibility bits (FUN_8013FAE0) name the
camera's view group. From the cliff group the town's cells are not visible, so its objects stood on ground that is never
drawn.

## Fixed

`GroundFootprint::open` lengthens each gather's triangle from its apex by the draw distance, and keeps it per area;
`GroundFootprint::drawn` says whether A00's last gather drew the cell under a world point. Both object culls
(`Cull::decide`, `coneCullBody`) keep an object past retail's reach only over a drawn cell. On the report state at
draw distance 100 the floating barrels, signs, gems and catapult are gone, and the far-cliff objects over drawn ground
(rope bridge view) stay. Perf on the report view: 182 Minsn per logic frame and 327 draws per present, against 216 and
395 before. Drawing the town's ground as well was tried and works, at 268 Minsn and 895 draws; not taken. The other
areas' cell tests are not RE'd, so `drawn` passes there.

## User direction (2026-12-03)

User, 2026-12-03 (device not named): "So vanilla game culls the whole town from that stand point? I wish they added
some LoD town there instead. I think we can render the town and increase the object cap, we shouldn't be limited by
any PSX or game limitations".

So: from the cliff the town is drawn, its ground as well as its objects (the drawn-ground option measured above, 268
Minsn and 895 draws), and the limits that would cut it short (the ground gather's 254-cell list, the 520-record
render pool) are raised rather than respected.

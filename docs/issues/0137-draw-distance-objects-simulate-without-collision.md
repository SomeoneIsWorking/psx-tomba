---
id: 0137
title: Objects only the draw distance keeps simulate without collision
status: resolved
created: 2026-12-10
---

# 0137 — Objects only the draw distance keeps simulate without collision

Found while fixing 0117. The cull keeps an object past retail's far limit when the draw distance setting
(`PSXPORT_TOMBA2_DRAW_DISTANCE`) reaches it. The object simulates (`obj+1`, the cull's return), but it joins its
render queue only at the draw (`Cull::appendWidened`), after the area's collision pass has walked the queues. So a
mover resting on a collider falls through it while seen from that far. For example, A00's pig basket on its pump
seen from past 6657 (type 5's far limit) and nearer than the draw distance's. Joining at cull time is not the
answer: 0093 showed a far collider (A00's kind-6 ramp, which tests only z) lifting movers retail never pairs with it.
The pair has to be decided some other way: hold the object's simulation at retail's reach while it is still drawn,
or pair far objects only with each other.

## Fix (2026-12-26)

`Cull::holds`: past retail's far limit, a prop (class 5) whose simulation has built a pose, and an actor (classes 2 and 9) the last collision
pass found standing on another object, hear that they are culled, as in retail, and are drawn in that last pose. The collision pass's last answer
is kept for the tick that simulates them again. A prop first seen from afar simulates one tick to get its pose. Other far actors go on moving.

Seen, with A00's basket left on its pump (`w8 800BF9E5 4`, then `warp 0/<n>`): at entries 3 and 5 it fell from y -3450 to the foot of the cliff
(-1375); now it stays where it was placed, and entries nearer the pump land it on the pump's top (-3389) as before.

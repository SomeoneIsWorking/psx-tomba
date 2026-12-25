---
id: 0137
title: Objects only the draw distance keeps simulate without collision
status: open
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
or pair far objects only with each other. Not started.

Looked at again 2026-12-26: an object's pose is built only by its own simulation, so it cannot be drawn while held at retail's reach. Both ways are
a design of their own.

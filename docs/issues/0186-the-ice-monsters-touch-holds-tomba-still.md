---
id: 0186
title: The ice monster's touch holds Tomba still with Cold set to Always
status: resolved
created: 2026-12-25
---

# 0186: The ice monster's touch holds Tomba still with Cold set to Always

Tomba once stood frozen in a snow area with the Abilities page's Cold and Snow on "Always". Reproduced 2026-12-25 in area 4 (`spot 4 1 23 3392
-10500 10600`, the Squirrel owned, not worn): set Cold to Always just after the touch and he stands in the freeze's first pose, pressing nothing moves
him, until the monster hits him again. With only Cold on Always from the start, each touch sinks him into the floor for four frames instead.

Cause: the touch puts him in the idle's substates 4 to 6 (thrown up, landing frozen), which only area 4's cold idle `0x80112B50` has.
`ActorTomba::idleColdGate` left that idle as soon as Cold was Always, and the normal idle `0x8005A970` does nothing in a substate above 3.

Fixed: on area 4's cold ground a freeze in substates 4 to 6 runs in the cold idle to its landing, whatever the setting; then the normal idle takes
over and he moves at once. Shown with the setting changed mid-freeze and with only Cold on: both are thrown and land. With both on
Always the touch knocks him back, he crosses area 5's cold field unharmed, and a freeze with both as worn is as before.
Not covered: area 11's whirlwind, whose fight a warp reaches only through its opening scene.

---
id: 0128
title: The `room` debug swap leaves the camera apart from Tomba
status: open
created: 2026-12-08
---

# 0128 — The `room` debug swap leaves the camera apart from Tomba

Found while showing plan 0064's story-scene yield in A05 (`warp 5/0`, `flag set -152 255`, `flag set -151 0`,
`room 7`). `room <key>` writes the room swap request a script writes (`0x800BF817` = key, `0x800BF818` = 5), and 6
once the door with that key waits at its release (`SceneTransition::stepSwapWaiter` case 3).

The swap runs phases 1 to 4 and back to 0, and room 7's list spawns A05's own Charles while the phase is 2 and 3 with
`0x800BF816` set. The picture is the swap's black screen through that stretch. After it the camera shows A05's ice
area while Tomba walks on in the house he started in, and Charles (plan 0064) stands inside that area's geometry
(`scratch/coop/run/a5t/t9s.png` in the coop lane). From the door's own side (`spot 5 4 3 15095 -11404 15100`) the
swap fades out and back the same way.

Not known yet: which writer of phase 6 and which state of the area's room owner (`FUN_80112020`, its +5) a script
pairs with the request, so the swap ends inside the room.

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
(that picture went with the lane). From the door's own side (`spot 5 4 3 15095 -11404 15100`) the
swap fades out and back the same way.

**What the release was** (2026-12-08, tomba2-decomp `docs/notes/scene-transitions.md`, Room swaps): phase 6 is a
script's request to leave the room, and phase 2 with the door waiting (+6 = 3) is the settled in-room state. Writing 6
as soon as the door waited took Tomba straight back out, which is the fade out and back seen above. `room <key>` now
writes only the entry request, and from inside that room a second `room <key>` writes the leave.

**Still open.** From the door's spot (`spot 5 4 3 15095 -11404 15100`, `room 7`) the swap now settles in the room:
0x800BF816 = 1, key 7, phase 2, Tomba free (G+4 = 1), placed at (15726, -9796, 12910). But nothing of the room is
drawn, only Tomba on black (`scratch/coop/0128/sheet.png` in the main checkout: at the door, after `room 7`, after the second `room 7`), and after `room 7` again the camera
looks at ice while Tomba is out of view. A script that writes 5 does more than the request: what it sets for Tomba's
place and the room's draw is not yet known. An entry inside a room (A01 entry 4) shows the in-room state the game
draws, so the scripts around A05 room 7's entry are the next place to read.

**Same in A01** (2026-12-08). `warp 1/0` then `room 2` settles in room 2 (0x800BF816 = 1, key 2, phase 2). The area's
room-entry hook ran: slot 0xF holds Charles's model, which only that hook loads (tomba2-decomp `charles.md`, His A01
model). But Tomba stays at the entry's spot (1688, -4300, 9024) on black. That blocks the faithful route to A01's
Charles scene: the trolley arrival into room 2 skips the hook, so with scene flag 70 forced to 20 there, the scene's
Charles is built from another model and the port faults drawing him.

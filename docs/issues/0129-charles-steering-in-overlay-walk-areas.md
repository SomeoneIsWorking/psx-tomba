---
id: 0129
title: Charles's steering in the areas whose overlay walks Tomba (A02, A07)
status: resolved
created: 2026-12-08
---

# 0129 — Charles's steering in the areas whose overlay walks Tomba (A02, A07)

Seen while showing plan 0064's walls: in area 2, pad 2's up and down seemed to move Charles along the screen's left
and right.

**The game's basis.** In these areas Tomba's walk comes from the mode overlay (`ActorTomba::frameTickFor`). A02's
pad read `FUN_8010B2D0` turns the d-pad into a direction byte (+0x147, 0x20 per 45 degrees, right 0, down 0x20, left
0x40, up 0x60), and `FUN_8010A8D0` (A07 `FUN_8010D0B4`, the same code) makes the heading
`(dir * 0x20 - *(s16 *)0x1F8000F2 + 0x1000) & 0xFFF`. 0x1F8000F2 is the camera yaw, written once a frame by
`FUN_8006D02C` from the eye-to-target vector, the same angle the scene camera matrix (0x1F8000F8) is built from.
Charles's `steer` already used that basis: right `(cos, sin)` and up `(-sin, cos)` of 0x1F8000F2, so he gets the
heading Tomba's walk gives for the same press.

**Measured** (`warp 2/0`, `warp 7/0`, pad 2 held per direction; `scratch/coop/0129/v2-sheet.png`,
`v7-sheet.png` in the main checkout: joined, then right, up, left, down): every direction moves him the way it moves Tomba on screen. The sideways moves seen
before were the A02 wall push sliding him along the back wall he walked into.

**The defect found.** Charles chose the sector snap by Tomba's sector byte (G+0x2A). The overlay walks never write
it, so it holds whatever the previous area left: on arriving in A07 from the town it is 1, and the sector snap ran in
an area without sectors and faulted in `Collision::snapObjectToTerrain` on his first step. He now takes the overlay's
wall push in exactly the areas whose overlay walks Tomba, from the one table the MAIN frame tick dispatches by.

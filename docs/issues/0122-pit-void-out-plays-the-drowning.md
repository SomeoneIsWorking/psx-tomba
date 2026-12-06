---
id: 0122
title: Pit void-out plays the drowning animation
status: resolved
created: 2026-12-06
---

# 0122 — Pit void-out plays the drowning animation

User, 2026-12-06: the pits-void-out mod plays the drowning animation; it should fall into the
pit as normal, then void out instead of a game over.

S027's mod (`PSXPORT_TOMBA2_PIT_VOID_OUT`, `HazardFall::deathFloorStep`) turned the death floor's substate 5 into
water's substate 4 from its first step, so a pit played the water fall's flounder and splash.

## Cause and fix

The death floor and the water fall end the same way: both pick the respawn entry (`Tomba_hazardRespawnEntry`
0x800662D8) and raise the reload request `0x800BF80D = 3`; the field run (0x80106F48) turns that reload into the
game over only because vitality is 0. The death floor's step 0 zeroes vitality and its shown value (stores at
0x8006793C and 0x80067944); that is the only point where it differs from water's outcome (RE in the decomp's
`docs/notes/hazard-falls.md`). With the mod on, `HazardFall` now runs that step 0 natively with
`Tomba_waterFallDamage`'s outcome in place of the stores: one point through `Tomba_damage` (skipped while
0x800BFAD7 is set, as water skips it), sound 0x23 (0x24 when that point was the last), shown vitality following;
the rest of step 0 and every later step are the retail substate 5. Off, the original runs untouched.

Shown on the Ally (2026-12-06, area 1's death floor through `spot 1 0 24 8500 -2600 14400`): the fall with the mod
on is retail's pit fall up to the reload (substate 5 throughout, `scratch/pit/ev/fall-compare.png`), then the fade in
at area 1 entry 1 with 3 of 4 vitality (`ev/on-respawn.png`); at 1 vitality it reaches 0 and shows the Game Over
screen as retail does (`ev/one-gameover.png`, `ev/off-gameover.png`). S027 has the runs.

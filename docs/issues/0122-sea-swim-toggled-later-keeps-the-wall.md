---
id: 0122
title: Swim in the open sea toggled in the area does not take effect
status: open
created: 2026-12-06
---

# 0122 — Swim in the open sea toggled in the area does not take effect

User report on the Ally, 2026-12-06: "'swim in the open sea' mod doesn't remove the invisible wall on the left if
toggled later also (not a big issue imo)".

`SeaSector::extend` ran only from `Pool::setupViewScroll`, when the seaside area was entered, so the setting changed
inside the area did nothing until the next entry, on or off.

## Fix (2026-12-06)

`SeaSector::sync` runs each frame at the frame driver's boundary, after the armed debug requests. In area 0, once
`Collision_areaInit` has pointed the scratchpad's table slot at `0x800ECF74`, it makes the table follow
`ModSettings::seaSwim`: on runs `extend` (the one owner of the copy), off points `0x800ECF74` back at the area's own
table (its address is kept in the free RAM's last word, so a state carries it). Either way `Collision_areaInit` runs
again so the scratchpad's table slot and sector 1 are reloaded.

Off while Tomba's sector (`G+0x2A`) is past the area's own count, in a sea run: the change waits until he is on the
beach, because the game's own answer to such a sector is `Collision_sectorFind` (sector 1, the probe moved to its
start), a jump. A state loaded with the other value of the setting is reconciled by the same check on its first frame.

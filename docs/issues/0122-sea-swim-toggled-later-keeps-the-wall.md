---
id: 0122
title: Swim in the open sea toggled in the area does not take effect
status: resolved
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

A state saved with the extension by an earlier build carries no own-table pointer; `sync` leaves such a state as it is
(it re-enters normally once the area is entered again).

## Proof (2026-12-06, Ally, hidden)

Town state, `warp 1/0` then `spot 0 0 1 3340 -704 3968` (A00 loaded with the setting off: table 0x8019F3FC), holding
left and tapping jump (`scratch/swim/swim_toggle.png`, left to right):

- off: stops at the fence, x 3322, sector 1;
- `cvar PSXPORT_TOMBA2_SEA_SWIM 1` in the area: table 0x8014E944 at the next frame; the same jump clears the fence into
  sector 51 over the sea (without the Swimming Pig Suit he is thrown back to x 3940);
- `cvar ... 0` while in sector 51: the table stays extended; once he is back in sector 1 it is 0x8019F3FC again;
- the same jump stops at the fence again, x 3322.

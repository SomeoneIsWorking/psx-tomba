---
id: 0177
title: A few in-betweens of the menu pages are refused when a page starts a sound or opens the card
status: resolved
symptom: at 60 fps a menu page repeats one picture when it changes
tags: [interpolation, menus]
created: 2026-12-24
---

# 0177: Menu page replays refused at sound and card calls

From the log of a player's long Tomba! 2 session on v0.3.0: 43 in-betweens refused, none of them in play. All are GAME's
page step G:8010810C replayed (issue 0119's section), stopped at:

- 14: BIOS B0:0x0E, called from ra 0x801FE070, under 0x8007C02C;
- 15 and 14: an SPU control read, 0x1F801DAA, in the sound code at 0x8001CF1C, reached under 0x8007C01C, 0x8007C0B4,
  0x80074BD8 (`SongSwitch_play`) and 0x80108328.

Each cost one repeated picture on a menu page as it opened or closed. B0:0x0E is the area DATA's reload when a card page closes; the SPU reads are the
sound settle `0x80074BC4` and the pause tone.

Fixed: a replayed page only draws. The card pages' load machine `0x8007BF20` runs its browser step and nothing else (`replayCardPage`), and
`AudioDispatch::settleField` and `SongSwitch::play` return. Shown 2026-12-25: pause, Options, Load data and back, twice into the pause menu: 0 of 390
in-betweens refused. The Save page and Quit game use the same three and were not opened.

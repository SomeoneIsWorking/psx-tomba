---
id: 0177
title: A few in-betweens of the menu pages are refused when a page starts a sound or opens the card
status: open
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

Each costs one repeated picture on a menu page as it opens or closes. As in 0119, the call belongs to the frame and not to
its drawing, so the replay should skip it. Not reproduced here yet, nor checked on a build after v0.3.0.

---
id: 0119
title: The Save page's replay is refused at the card poll
status: resolved
created: 2026-12-06
---

# 0119 — The Save page's replay is refused at the card poll

Found while measuring issue 0105 on the Save screen (New Game, `spot 0 0 1 4330 -1052 3968`, up, circle, circle,
cross). Every in-between there was refused, so at fps60 each logic frame's picture was shown twice:

```
[redraw:warn] the redraw of 0x8010810C reached bios-call @0x000000A0 function 0xAB (stopped at pc 0x8010810C,
  ra 0x8018A238; returns 0x8018A238 0x8018FBF8 0x8007BE70 0x8007BFCC 0x8010848C 0x801087DC)
[redraw:warn] the redraw of 0x8010810C reached bios-call @0x000000B0 function 0xB (... ra 0x8018A260 ...)
[replay] run-end: 903 interval(s) replayed (903 in-between(s)), 474 refused by the section
```

## Cause

The page replays GAME's page step G:8010810C (`DrawSection::Variant::Page`). On the card pages (4 and 8) the page step
runs `CardMenu_loadMachine` (0x8007BF20), `CardMenu_step` (0x8007BE18) and CRD's `CardBrowser_step` (0x8018FBCC),
whose first call is the port check CRD 0x8018A1E8 (tomba2-decomp `asm/crd/1E8.s`). The check polls one port a call:
in phase 0 it calls `_card_info` (A0:0xAB) and moves to phase 1; in phase 1 it calls `TestEvent` (B0:0x0B) on the
card events and settles the port's result. It returns the browser's last settled result, browser+0x41, and writes
only the browser record. The BIOS calls keep their state in the HLE card driver, outside guest memory, so a replay
cannot put them back and stops at them.

## Fix

The poll belongs to the frame, not to its drawing. `CardCheck::checkPort` overrides CRD 0x8018A1E8: a live frame
runs the original; a replay of the page returns browser+0x41 as the frame left it and calls nothing.

Ally, judgement settings, unpaced, two runs: 0 of 1379 and 0 of 1346 in-betweens refused (474 of 903 before); no
redraw warnings. The slot page holds still, so its eight consecutive presents are identical and the page matches the
build before byte for byte. Replaying the page now costs its in-betweens: replay 1.90 to 5.48 Minsn per logic frame,
present 4.1 to 7.6, frame 14.4 to 21.4.

Picking a slot (cross on the slot page) then refused 7 more in-betweens: `_card_info`, `TestEvent` and B0:0x42 reached
inside CRD's card-file code. Every one is reached from `CardBrowser_runOp` (CRD 0x8018F660), which `CardBrowser_step`
calls first, after clearing the operation result +0x3E, to step the browser's operation (+0x3F: port info and load,
directory scan, open, read, write) and set +0x3E when it ends. `CardCheck::runOp` overrides it: a live frame runs the
original; a replay of the page runs no step of the operation and leaves +0x3E busy. Two runs (slot page, cross, the
file list): 0 of 1570 and 0 of 1572 in-betweens refused (7 of 1549 before), no redraw warnings, and the slot page,
the list a second after it and three seconds after it byte-identical across the runs and to the build before.

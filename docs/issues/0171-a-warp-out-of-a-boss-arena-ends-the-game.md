---
id: 0171
title: Entering the beach or loading a save there can end the game with sea swimming on
status: resolved
created: 2026-12-24
---

# 0171 — Entering the beach or loading a save there can end the game with sea swimming on

Found while checking 0139, with sea swimming on: `warp 10/1`, about 1000 frames there with some walking, then `warp 0/0`
ends the process: `SeaSector: the beach's first cell has no floor line`, thrown by `SeaSector::extend` from
`SeaSector::sync` (`game/world/sea_sector.cpp`).

## Cause

An area change writes the new area's number (`0x800BF870`) before it loads anything: for one frame the number says beach
while the code and tables in RAM are still the last area's, and that area's setup has run, so nothing told `sync` to
wait. It read the last area's collision table and ground lists as the beach's, on every entry to the beach. Whether that
ended the game depended on what the last area holds there.

The guest keeps the area that really stands in RAM apart, at `0x1F8001FF`: the area load (`0x800452C0`) writes it, and
the game's reset (`0x8007982C`) and the GAME stage's start (`0x80108720`) set 0xFF. One writer is not a load: loading a
save (CRD `0x8018B1A4`) copies the old current-area byte there, so a beach save loaded on the title makes both numbers 0
with nothing loaded, until the GAME stage's start has run.

## Reach

Not only warps. With the build before the fix, sea swimming on:

- Every change into the beach reads the wrong tables. Warping to 0/0 from entry 0 of each area (entry 1 of area 10) ended
  the game from areas 4, 8 and 10; the other 18 went on.
- In area 4, Start, Load data, a save made at the beach: ends the game.
- In area 4, Start, Quit game, then Load Game on the title, a save made at the beach: ends the game.

## Fix

`SeaSector::sync` works only while the GAME stage runs past its start and `0x1F8001FF` names the beach as well as
`0x800BF870`.

## Shown 2026-12-24

The five cases above go on into the beach, the sea's extension in place from its first frame, and turning sea swimming
off and on there still takes it away and brings it back. The crash report 20261215-211641 is the title's case of
this (0170).

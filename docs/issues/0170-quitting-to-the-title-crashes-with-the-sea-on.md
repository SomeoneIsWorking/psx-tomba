---
id: 0170
title: Quitting to the title crashes with sea swimming on
status: resolved
created: 2026-12-22
---

# 0170 — Quitting to the title crashes with sea swimming on

Found while checking 0150: from the state of `20261220-210951` (not the seaside), Start, Quit game, Yes ends the
process two frames after the title stage starts.

## Cause
The title sets the current area to 0, the seaside's number, while the area table pointers still name the last area's
tables in RAM the title has reused. `SeaSector::sync` saw the seaside without its extension and read those tables
(`GroundSurface`, a read outside RAM).

## Fix
`SeaSector::sync` works only while the GAME stage runs.

## Shown 2026-12-22
The same quit, which ended the old build at frame 195, goes on into the opening movie, whose picture shows.

The crash report 20261215-211641 (Ally, build 3aaa1a81, `GroundSurface` from `SeaSector::extend`, a read at 0x80800000)
is this defect: its log ends at the title, just after an attract demo, with the area back at 0. The cause it shares with
0171, tables read by the current area's number instead of the loaded one, is fixed there.

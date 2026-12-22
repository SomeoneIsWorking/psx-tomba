---
id: 0170
title: Quitting to the title crashes with sea swimming on
status: fixed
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

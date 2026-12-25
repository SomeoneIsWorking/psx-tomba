---
id: 0189
title: the program closes when the title is left alone through its second demo
status: resolved
symptom: left at the title, the second demo ends in a crash as Tomba goes through a door
state_items: []
tags: [crash, scene]
created: 2026-12-25
updated: 2026-12-25
---

# 0189 — the program closes when the title is left alone through its second demo

## Cause
Tomba reaches a door about 770 of the demo's 900 frames in. The door actor (FUN_80026AD0) sets the stage machine's
sm[0x4c] = 3 for GAME's field machine, which swaps the room; the attract runs only its own frame function, so the next draw
read model records the swap had replaced (0x80132DC0 with a model at 0x331D5DE8).

## Fix
`demo_frame_s7` ends the demo when sm[0x4c] is set, as its timer would two seconds later.

Shown 2026-12-25: every demo plays and the title returns to its movie.

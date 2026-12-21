---
id: 0159
title: The torch corridor scene ends at once without a press
status: resolved
created: 2026-12-22
---

# 0159 — The torch corridor scene ends at once without a press

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-213519`. Each folder holds the state.

The walk down the torch-lit corridor should last a few seconds and be skippable by a press. It is skipped immediately
with no button pressed.

## Resolved 2026-12-22

Cause: `game/scene/field_transition.cpp:FieldTransition::main`, case 2. The walk is the game's wait for the area's disc
read, and the port's load is complete in case 0, so the walk lasted one frame between the 31-frame fade in and the
31-frame fade out. The load-done flag `0x1F80019B` was also up from the start, which makes the corridor's light
(`FUN_8002C920`) close in at once and stops new torches.

The corridor now lasts 150 frames, five seconds (goal G005): case 2 counts the walk and raises the flag when it ends.
Start or Cross ends it at any point.

Shown with `door 0 9` (`scratch/fire22/corridor.jpg`; row 1 before, rows 2 and 3 after): torches keep coming, the fade to
white starts at frame 126 and the field is back by 165, where it was at 72 before. Start at frame 60 and Cross at frame
12 each lead to the field's own fade in. `leave 0 9 3`, the climb, has the same length. The report's own state holds the
flag already raised, so replaying it shows the light pass by before the fade; a door entered in this build does not.

---
id: 0157
title: Opening the menu cuts the dialogue music
status: resolved
created: 2026-12-22
---

# 0157 — Opening the menu cuts the dialogue music

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-212446`. Each folder holds the state.

Opening the pause menu during a dialogue: the menu's sound interrupts the music that the dialogue plays.

## Cause

The menu's opening and closing sounds are sequenced songs (0 and 1). `SongSwitch` (FUN_80074BF8) plays one song at a
time, so each parked the dialogue's tone until it ended: 12 to 16 frames of silence under every press of Start.

## Fix

Over a dialogue's tone `SongSwitch::playOver` starts the sting as a second sequence with voices of its own, after the
tone's, and the tone stays the current song. `SongSwitch::tick`, from `AreaSlots::updateTail`, gives those voices back
once the sting has ended. Other jingles over a tone still park it.

Checked on the report's state with the menu closed, opened and closed again: before, the tone's sequence (song 4)
stopped at each press and its position stood still; now it plays and advances through all three, the sting plays
beside it, and the voice reserve goes 8, 22 and back to 8.

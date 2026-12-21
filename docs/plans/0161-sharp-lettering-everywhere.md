---
id: 0161
title: Sharp lettering for the text that is still bitmap
status: planned
created: 2026-12-22
---

# 0161 — Sharp lettering for the text that is still bitmap

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-210205`, `20261220-210909`, `20261220-211822`, `20261220-212203`, `20261220-213654`. Each folder holds the state.

The title menu's rows and the 8x16 and 8x8 fonts have sharp replacements (0067). Still bitmap:

- the Load caption of the load screen and "Game Over!", both in the title menu's lettering style;
- the pause menu's tabs: Items, Event, Status, Help;
- the area name on its row of stakes ("The Laughing Door"), the score numbers and "Full!!";
- the wide message font ("You can't enter in your present state!", "Banana acquired!", "You need more sand!").

Each keeps the game's layout, colours and animation; only its letters are redrawn.

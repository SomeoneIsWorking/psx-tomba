---
id: 0161
title: Sharp lettering for the text that is still bitmap
status: done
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

Progress (2026-12-22): every item above has its font in `game/ui/text_fonts.h` and its drawer names it
(`text_fonts::spriteFont` for the sprite pieces, the message and gauge drawers for theirs). The popup's digits, "Full" and
"!!" are in the art's own marker hand, pen strokes drawn over it (`tools/art/popup_font.py`, psxport `PopupHand.ttf`).

- Shown in the running port (20261220-211822's state): the score numbers, "Full!!", the area name's letters, the wide
  message font and the gauge's number.
- Shown 2026-12-24 (Ally, hidden, ires 0, 3840x2160 sink, aspect 3, match the sink): Load on the pause menu's Load data page, Save on
  the save page, "Game Over!" after `gameover`, and Items, Event, Status and Help, each both chosen and not. All draw
  sharp in the game's colours and places; nothing needed a fix. The save page was opened by writing the game's page
  number (`sm[0x6B]` = 8), the others by their buttons.

---
id: 0173
title: Tomba! 1 has the settings menu Tomba! 2 has
status: done
created: 2026-12-24
---

# 0173 — Tomba! 1 has the settings menu Tomba! 2 has

Player wish on Quiver, 2026-12-24 (v0.3.1): Tomba! 1 lacks the settings menu of Tomba! 2. Part of psxport plan 0281.

## Built

- A menu of its own, `titles/tomba1/assets/menu/`, after the game's screens: the pause menu's pale box with its cream and brown frame, its
  yellow bar, and the wooden plank over the item screen. We drew the pictures (`tools/art/tomba1_menu.py`). The letters are Patrick Hand and
  Caveat Brush, both under the Open Font License. Pages: Picture, Gameplay, Sound, Controls, Saves, More.
- It opens from OPTIONS on the title, from an Options row in the pause menu (between Pause and Exit Game) and with Esc (`OptionsMenu`).
- Message speed and stereo or mono are the port's settings now (`GameOptions`). A loaded save no longer changes them.

## Seen

2026-12-24 on the Ally at 1920x1080: every page; opened from the title's OPTIONS, from the pause menu's row and with Esc, and closed back to
each; the title waited behind it; message speed and mono reached the game.

## Left out

- Vibration: the port drives no motor in Tomba! 1.
- Screen adjust: it moves the picture on a television.
- The page of six button layouts: Controls sets each action.

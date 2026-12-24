---
id: 0180
title: Quick save, speed-up and a menu that stops the game, in both games
status: done
created: 2026-12-24
---

# 0180: Quick save, speed-up and a menu that stops the game

Both games' part of psxport plan 0288.

- **Quick save and quick load** are on (F5, F9, the Saves page). Saving works while the field runs, its talk and pause menu included; loading works there and on
  the title. Elsewhere a notice says that it cannot be done.
- Tomba! 1's states carry its task slots (`titles/tomba1/game/core/state/title_state.h`), so a bug report's state loads too. Tomba! 2's
  also carry a boss fight's hit points, which are the port's own (`BossFight`); states without them still load, the fight starting from full.
- **Speed Up** is the key left of 1, since Tab opens Items in both games. Its two settings stand on the Controls page.
- **Esc** in play stops the game behind the menu (psxport's `MenuPause`).

## Seen

2026-12-24, on the Ally, hidden and silent, both games: a save in the field, then a load after moving, from another area, over the pause menu
and on the title after a fresh start; the game played on each time and could change areas. A save made over the pause menu loads into it.
Each game's own clock stood still while the menu opened with Esc was up, in play and over the pause menu (where it otherwise runs).
With the speed-up key held the clocks ran at three times their rate: 360 steps in two seconds instead of 120 in Tomba! 1, 180
instead of 60 in Tomba! 2.

Not seen: a boss fight across a load.

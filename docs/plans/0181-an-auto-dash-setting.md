---
id: 0181
title: Both games have an Auto Dash setting
status: planned
created: 2026-12-25
---

# 0181: Auto Dash

Asked for on 2026-12-25, for Tomba! 1 and Tomba! 2; recorded, not started.

A setting on each game's Gameplay page: with it on, Tomba dashes whenever he runs, with no button held. Off is the original and the default.

## Design

- With Auto Dash on, holding Dash walks at the original's normal speed, so a careful step stays possible. The touch button does the same.
- Dash is Square in both games, and Square has other uses, so holding it down for the player is not enough:
  - Tomba! 2: it speeds up scenes. A scene must not speed up from Auto Dash; the touch button's rule for a dash left on
    (`docs/controls.md`) already covers this case.
  - Tomba! 1: it is also Talk and the swimming stroke. Talk already gets a press of its own while Dash is held (`PadMode`); the stroke must
    still be the player's own tap.
- To read first in each game: what a dash held all the time changes besides speed, such as jump length, slopes, ledges, carrying and swinging,
  and any place where the game waits for a new press of Square.

## Done when

In both games the setting makes Tomba dash from the stick or the direction keys alone, Dash held walks, and talking, swimming, scenes and
menus behave as they do with it off.

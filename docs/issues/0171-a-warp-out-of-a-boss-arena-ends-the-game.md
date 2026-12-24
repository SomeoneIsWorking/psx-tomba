---
id: 0171
title: A warp from a boss arena to the beach ends the game
status: open
created: 2026-12-24
---

# 0171 — A warp from a boss arena to the beach ends the game

Found while checking 0139, with sea swimming on: `warp 10/1`, about 1200 frames there with some walking, then `warp 0/0`
ends the process: `SeaSector: the beach's first cell has no floor line`, thrown by `SeaSector::extend` from
`SeaSector::sync` (`game/world/sea_sector.cpp`). Seen once; not looked into, and not seen on a path a player can take.
See 0170 for the same owner reading tables of another area.

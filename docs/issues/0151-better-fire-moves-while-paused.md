---
id: 0151
title: Better fire keeps moving while the game is paused
status: resolved
created: 2026-12-22
---

# 0151 — Better fire keeps moving while the game is paused

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-210509`. Each folder holds the state.

Under the pause menu the flames still sway and throw embers. They should stand still with the game.

## Resolved 2026-12-22

`BetterFire` took its time from `ReplayClock` on the frame tick `0x1F80017C`, which `Engine::fieldFrame` counts up under
the pause menu too, while the updates behind the page gate `0x1F800136` stop. Its time is now `PlayClock`'s, which
counts a tick only while the gate is 0. A burst's age no longer runs between ticks there either.

Shown at the report's state (presents 20-31): before, every present differed from the last (mean 0.018 grey levels);
after, all twelve are identical, as with better fire off. Pictures: `scratch/fire22/m509.jpg`.

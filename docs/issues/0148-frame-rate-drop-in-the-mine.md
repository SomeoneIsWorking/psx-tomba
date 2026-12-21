---
id: 0148
title: The frame rate drops hard in the mine
status: open
created: 2026-12-22
---

# 0148 — The frame rate drops hard in the mine

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154858`. Each folder holds the state.

On the walkway above the lava, with flames, chains and fire pillars in view. See 0105 for the general frame cost.

## Cause

The round chain links that "Solid objects" draws: `game/render/chain_model.cpp:ChainModel::draw` through
`game/render/round_bar.cpp:RoundBars::path` and `quad`. The draw section runs twice a logic frame, so they are paid in
game-logic and again in the replay.

Measured 2026-12-22 from the report's state (Fedora, unpaced, 3840x2160, fps60, 400 logic frames), p50 Minsn per logic
frame; two runs of main agree within 0.01%:

| | game-logic | replay | render thread | all threads | draws a present | triangles a present |
|---|---|---|---|---|---|---|
| main bb8ea0a5 | 222.3 | 230.1 | 107.0 | 643.2 | 1359 | 11.6 k |
| Solid objects off | 25.2 | 23.1 | 25.7 | 88.1 | 72 | 2.9 k |
| Better fire off | 222.3 | 230.0 | 97.5 | 632.5 | 1359 | 11.6 k |
| before dabd80e0 | 157.3 | 161.5 | 82.8 | 457.2 | 1055 | 10.0 k |

In a flat instruction profile about 22% is psxport's `HostMemory` (each quad's template goes through it a byte or a
halfword at a time), 18% libm (trigonometry and `pow` per corner), 13% the projection of four corners a quad though
neighbours share them, and 25% the record and its planner, which follow the triangles and draws.

## Open

The fix: a ring's sections built and projected once, its packets built without `HostMemory`, no trigonometry per
corner, fewer sides for links small on screen, and links that batch. Turning "Solid objects" off avoids the cost.

# 0014: a bug report's machine state cannot be loaded

Status: resolved (2026-12-24, plan 0180). Owner: `TitleState` (`titles/tomba1/game/core/state/title_state.h`).

## Observed
`PSXPORT_LOAD_STATE=<report>/state.bin` with report `20261210-090352` (the Save page) logs
`[state] loaded ... 16 sections` and then shows the SCEA card: the game boots again (`scratch/t1fix/save0`).

## Cause
`GuestTaskSlots` keeps each task's saved R3000 context, entry and resume address on the host, and the area
overlays' natives (`installOverlaySpriteGroups`, `BackdropRing`) are bound when an overlay's read lands. None of it
is in the state, so after a load the slots are the fresh session's. Tomba! 2 saves the same through its
`TitleState` section (`game/core/entry/title_state.*`).

## Needed
A Tomba! 1 state section for the task slots (and `DiscLoader`, `ScreenSkip`, `DevWarp` progress), with the overlay
natives rebound to the restored image in `restored`. States written before it stay unloadable.

## Fix
`TitleState` carries the task slots, and `OverlayNatives` binds the area overlay's natives to the restored image. States written before it
stay unloadable.

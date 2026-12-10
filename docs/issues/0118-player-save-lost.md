---
id: 0118
title: The player's save is gone
status: resolved
created: 2026-12-05
---

# 0118 — The player's save is gone

User, 2026-12-05, Fedora: the Tomba save is missing

## Cause

The memory card had no owner of its own: with no `PSXPORT_CARD` and no title default, `Memcard::resolvePath`
(psxport `runtime/psx/platform/memcard.cpp`) opened `scratch/saves/card.mcr` under the working directory. The player's
launcher and every agent run from the title root therefore shared `psx-tomba/scratch/saves/card.mcr`, in a tree that
`scratch_gc.py` may clear and that agent runs write into (last written 2026-12-05 17:24, during an agent's
check runs). Saves belong in the OS user-data folder (release skill), never the checkout.

## Resolution

The card now lives with the player's other files: with no `PSXPORT_CARD`, `Memcard::resolvePath` opens `card.mcr` in
`Game::userDataDirectory` (psxport `runtime/psx/game/game.cpp`), `<user data>/<HostIdentity::userDataName>/`, the one
resolver the bug reports use too; Tomba 2 declares `tomba2`, so on Linux the card is `$XDG_CONFIG_HOME/tomba2/card.mcr`,
else `~/.config/tomba2/card.mcr` (lucent `user_data_directory` reads `XDG_CONFIG_HOME`, not `XDG_DATA_HOME`), beside
`bug-reports/`. The `scratch/saves/card.mcr` fallback and `HostIdentity::cardDefaultPath` are gone (Mega Man X4 and
Toy Story 2 declare `megamanx4` and `toystory2` instead). psxport's `agent_environment` gives every agent and tool run
`scratch/saves/card.mcr` of its working directory when the caller names no card, so agent runs never open the
player's card. Old cards: the player's earlier saves were in `psx-tomba/scratch/saves/card.mcr`; the operator restored
the newest copy (the 2026-11-21 report's card) to `~/.config/tomba2/card.mcr` on Fedora.

Shown 2026-12-06 on the Ally (`tomba2_port scratch/bin/tomba2/SCUS_944.54`, no `PSXPORT_CARD`, `XDG_CONFIG_HOME` and
`XDG_DATA_HOME` in the lane's `scratch/card/`): the run logs `[card] .../scratch/card/xdgconfig/tomba2/card.mcr` and
formats a blank card there; nothing is written under `XDG_DATA_HOME` or the title's `scratch/saves/`. With the real
defaults that is `~/.config/tomba2/card.mcr`, beside `~/.config/tomba2/bug-reports/`.

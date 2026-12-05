---
id: 0118
title: The player's save is gone
status: investigating
created: 2026-12-05
---

# 0118 — The player's save is gone

User, 2026-12-05, Fedora: "Where did my Tomba save go?"

The memory card has no owner of its own: with no `PSXPORT_CARD` and no title default, `Memcard::resolvePath`
(psxport `runtime/psx/platform/memcard.cpp`) opens `scratch/saves/card.mcr` under the working directory. The player's
launcher and every agent run from the title root therefore share `psx-tomba/scratch/saves/card.mcr`, in a tree that
`scratch_gc.py` may clear and that agent runs write into (last written 2026-12-05 17:24, during an agent's
check runs). Saves belong in the OS user-data folder (release skill), never the checkout.

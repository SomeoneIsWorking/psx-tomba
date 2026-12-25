---
id: 0188
title: a new game ended the program in the opening's view over the village
status: resolved
symptom: the program closes during the opening, about 20 seconds after the fishing scene starts
state_items: []
tags: [crash, render]
created: 2026-12-25
updated: 2026-12-25
---

# 0188 — a new game ended the program in the opening's view over the village

New game, no input, 16:9 with the default draw distance: passes grow from 14 KB to the whole 160 KB of both packet pools as
the camera swings over the village, then `PacketPool::reserve` aborts in `FxSpriteSwarm`. 0058 measured 90 KB at most before
the draw distance grew. Both v0.4.0's build and the unreleased v0.4.1's do it.

## Fix
`PacketPool::makeRoom`, between two objects: past 96 KB the pass's packets go to the host's packet store at the same point of
the draw order (psxport `HostPackets::takeOver`) and the pool starts over.

Shown 2026-12-25: the opening plays to its first dialogue in 16:9.

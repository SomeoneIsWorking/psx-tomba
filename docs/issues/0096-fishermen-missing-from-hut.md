---
id: 0096
title: Fishermen missing from their hut
status: resolved
created: 2026-12-02
---

# 0096 — Fishermen missing from their hut

User, 2026-12-02, Ally (report `20261202-142145`, pad frame 22468): "fishermen here are missing, idk if this is
intended, maybe they disappear after some event".

## Cause

`game/world/spawn.cpp:Spawn::despawn` released a node's render records only for class 4, but the guest
`Spawn_despawn` (`0x8007A624`) releases them for classes 1-4 (tomba2-decomp `render-records.md`). Entering the hut
despawns the town's 18-part class-3 townsfolk, so each visit leaked their records. In the report, six dead nodes
still held 108 records, 9 were free, and the fisherman init (`0x8012C910`) gave up for lack of records.

## Fixed

Despawn now releases records for classes 1-4. On a fresh town load, walking in through the hut door shows both
fishermen, with 63 records still free, and no allocated record is left without a live owner.

## Resolution

e5e99f45: `Spawn::despawn` releases render records for classes 1-4 as guest `0x8007A624` does.

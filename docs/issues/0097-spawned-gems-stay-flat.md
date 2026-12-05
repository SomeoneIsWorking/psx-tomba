---
id: 0097
title: Spawned gems stay flat
status: resolved
created: 2026-12-02
---

# 0097 — Spawned gems stay flat

User, 2026-12-02, Ally (report `20261202-142216`, pad frame 22814): 3D gems do not apply to gems spawned later, such as
from chests and these.

Marked: a gem popped from the drum post by the pond. Plan 0071's 3D gems cover the area's placed gems only.

## Cause and fix
A spawned gem is an item actor (behaviour `0x8004C238`), not a record: its init runs `BillboardKind_apply` with its kind
at node+3, and the object walks draw it through `Render_billboardCompose2`, which `GemModel` never saw.
`GemModel::isGem` names a gem by its kind (4-10) and the CLUT `BillboardKind_apply` stored for that kind at node+0x5C;
`Render::billboardCompose2` draws such a node as the solid. Shown at the report's state: the gem popped from the drum
post is faceted (`scratch/i0097/cmp.png`).

## Resolution

c25d4835: `GemModel::isGem` names spawned gem actors by kind and CLUT; `Render::billboardCompose2` draws them as solids.

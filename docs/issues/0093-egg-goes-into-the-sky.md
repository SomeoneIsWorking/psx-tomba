---
id: 0093
title: Egg goes into the sky
status: resolved
created: 2026-12-02
---

# 0093 — Egg goes into the sky

User, 2026-12-02, Ally (report `20261202-141911`, pad frame 20036): an egg flew into the sky.

Marked: the spotted egg on its nest, above the seesaw, while the "Use ← or → to move" prompt shows.

## Cause and fix

`game/render/cull.cpp:Cull::performBaseCull` queued objects that only the draw distance (or the wider cone) keeps into
the render queues, which A00's object collision pass `FUN_80112C0C` also pairs. The kind-6 ramp at x 14405, kept by the
doubled far limit, tests only z, so it set the catapult egg at x 7061 (z in its band) on its own surface 405 above the
beam; in the egg's resting state nothing returns it (tomba2-decomp `docs/notes/object-collision-pairs.md`). The cull now
holds those objects back and each render walker appends them as it takes its queue (`Cull::appendWidened`), so the
collision pass sees retail's queues and the draw still shows them. Shown on the report's state: the egg's guest
collision stores stop; spawned fresh at the seesaw, both eggs stay on their beams (y -1515 and -1560) while Tomba walks
under them.

## Resolution

59b7cfab: `Cull::appendWidened` adds draw-distance-only objects to the render queues at the draw, so the collision pass `FUN_80112C0C` sees retail's queues.

# 0105 — Terrible performance

User, 2026-12-03 (device not named; the Ally install was updated just before): "Tomba! 2 has terrible performance
still". Reported after plan 0073 (sun shadows from GPU-resident meshes, psx-tomba 3e8d6eb7) landed.

## Reproduce

Town (`scratch/i0092/stops/s2.state`), the player's settings, unpaced with `PSXPORT_DEBUG=perf`: 294 Minsn per
logic frame (present 109, replay 94, game-logic 61). A flat `perf record -e instructions:u` profile puts Beetle's
software rasterizer (`DrawSpan`, `DrawTriangle`) at about 13% and the record planner's per-row written marks
(`RecordPlanner::Builder::addTriangle`, `WrittenMap::mark`) at about 28%.

## Cause

`game/render/fence_slab.cpp:FenceSlab::edges` and `game/render/gem_model.cpp:shades` read their texels through
`vram().all()` once per drawn fence or gem per frame (also in every replay in-between), which makes the deferred
device rasterize its whole pending command log in software.

## Fix

Both read only the rects they test (the CLUT row and the art's texel rows) through `DeviceVram::read`, which
pending uploads answer without drawing. Town: 266 Minsn per frame (replay 94 → 57), and DrawSpan is gone from the
profile. The record planner remains the largest owner.

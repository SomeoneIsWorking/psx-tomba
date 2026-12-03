# 0105 — Terrible performance

User, 2026-12-03 (device not named; the Ally install was updated just before): "Tomba! 2 has terrible performance
still". Reported after plan 0073 (sun shadows from GPU-resident meshes, psx-tomba 3e8d6eb7) landed.

User, 2026-12-04, on Fedora (this desktop): "It was here with nothing else running, you are still basically telling
me that this system is too weak for a 30 year old game with slightly uplifted graphics". The device is the Fedora
desktop, idle. The port's per-frame overhead is the defect, not the host.

## Reproduce

Town (`scratch/i0092/stops/s2.state`), the player's settings, unpaced with `PSXPORT_DEBUG=perf`: 294 Minsn per
logic frame (present 109, replay 94, game-logic 61). A flat `perf record -e instructions:u` profile puts Beetle's
software rasterizer (`DrawSpan`, `DrawTriangle`) at about 13% and the record planner's per-row marks
(`RecordPlanner::Builder::addTriangle`, `WrittenMap::mark`) at about 28%.

The Ally's last player run (2026-12-03 12:29-12:35 UTC, `~/.local/state/psxport/tomba2_port/last-run.log`, the
build before plan 0073) held 29.9 logic fps outside the game's pause menu. On mains power at the `balanced` profile
the Ally runs the town unpaced at 49.5 logic fps, so the frame used about 60% of its budget and a lower handheld
power limit leaves little margin.

## Cause

- `game/render/fence_slab.cpp:FenceSlab::edges` and `game/render/gem_model.cpp:shades` read their texels through
  `vram().all()` once per drawn fence or gem per frame (also in every replay in-between), which makes the deferred
  device rasterize its whole pending command log in software.
- `psxport runtime/psx/gpu/record_raster_setup.cpp:RecordPlanner::Builder::noteReads` marked every op's texel rect
  into the `read_` bitmap row by row (130k rows per plan in the town) to answer a question only fills ask.
- `clipPolygon` cut a triangle that lies wholly in the image through all four sides of each margin canvas's clip.

## Fix

- Fences and gems read only the rects they test through `DeviceVram::read` (psx-tomba a21afde0).
- `read_` is a `ReadMap`: reads are kept as rects and marked only when a fill's rect meets their bounds (psxport
  36b4b096).
- A triangle wholly past one side of a clip leaves `clipPolygon` at once (psxport 7038b670).

Town after all three: 250 Minsn per logic frame (present 92, replay 57), draws unchanged. On the Ally with the
player's settings (ires 2, fps60, 1080p sink) the town and all twelve 2026-12-02 bug-report states present every
vblank paced (0 missed, GPU 0.7-3.1 ms per present); the installed copy was rebuilt and reinstalled on 2026-12-04.

## Open

The screen and power mode the user saw it on are not known; it was not reproduced on HEAD. What remains per logic
frame in the town, by owner: the record planner about 25% (per-triangle setup and per-row written and depth-group
marks), guest memory bookkeeping (owner ledger, write rollback, vertex places) about 13%, the GP0 record tap about
10%, Beetle's GTE about 10%.

# 0105 — Terrible performance

User, 2026-12-03 (device not named; the Ally install was updated just before): "Tomba! 2 has terrible performance
still". Reported after plan 0073 (sun shadows from GPU-resident meshes, psx-tomba 3e8d6eb7) landed.

User, 2026-12-04, on Fedora (this desktop): "It was here with nothing else running, you are still basically telling
me that this system is too weak for a 30 year old game with slightly uplifted graphics". The device is the Fedora
desktop, idle. The port's per-frame overhead is the defect, not the host.

User, 2026-12-04, Fedora: "You can do whatever it takes to solve these problems. Take all the time you need. Port
the entire game if you need to." The fix is not bounded to small cuts: any layer the cost needs removed is in scope,
up to native ports of the guest code.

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

Not reproduced paced here: the host was busy, and the user's run log was truncated by the 2026-12-04 Ally install
(the launcher resets `last-run.log`). The GPU is not the limit: 4.6 ms per present at ires 8x on the 4K sink. The CPU
is: the town costs 250 Minsn per logic frame, and this host ran it at about 47 logic fps unpaced, so each 16.7 ms
present gets about 10 ms of serial work and any spike misses a vblank. The guest's own code is under 5% of that.

Town, fps60 on: game-logic 61, replay 57, present 92, other 37. With fps60 off: 145 (present 44), so interpolation
costs 105 (the sandboxed rerun of the draw section, its write journal, and a second full plan). Cuts, largest owner
first, each measured on the town and checked on Spyro:

1. Record planner, about 25% across both plans: in addTriangle the per-row loop is 30% and placeTriangle 15%.
2. Per-store bookkeeping on every guest store (`Core::bookStore`, `writeGuestMemory`, `notifyExecutableWrite`,
   `VertexPlaces`, `OwnerLedger`), about 9%.
3. The GP0 submit feeding Beetle's deferred device and the record tap for every command, about 10%.
4. GTE through Beetle (`GTE_BindState`/`ReadCR`/`WriteDR` per op), about 10%.

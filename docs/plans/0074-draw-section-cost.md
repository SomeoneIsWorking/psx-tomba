---
id: 0074
title: The draw section's cost
status: in-progress
created: 2026-12-05
---

# 0074 — The draw section's cost

User, 2026-12-05, Fedora: "Tomba 2 still runs terribly" (issue 0105), and "Work on Tomba 2 and optimizations
primarily".

After psxport plan 0219's branches (GTE, emit path, planner, GPU registers) the town costs about 150 Minsn per logic
frame, by estimate. About 80 of that is the draw section. It runs twice a frame (the real draw and the replay), it
mirrors the guest's instructions one by one, and its packets are then walked and decoded word by word. Guest code
itself is about 44K instructions a frame. Shares below come from a frame-pointer profile of the town after plan 0219
step 7 (Fable consulted, 2026-12-05).

## Units, in order

1. **OpenSea builds only what the view shows** (`game/render/open_sea.cpp`, `view_clip.*`, `shore_water.*`).
   - Today it builds a full ring of far sea and a 32x32 near lattice. Each `ShoreWater::strength` is a linear scan.
   - Each polygon rebuilds the view rotation, and each of its five cuts allocates a vector. About 19 Minsn.
   - Fix: read the view once, reject a polygon wholly outside one plane before cutting, clip in a fixed buffer, and
     cache lattice strength per corner keyed on the shore's generation.
2. **Ground and field emitters in host form** (`overlay_ground_gt3gt4.cpp`, `overlay_gt3gt4.cpp`, `model_packet.*`,
   the packet pool; psxport `cpu/gte.h`, `present/emit_memory.h`). They store GTE FLAG/OTZ to scratch and read them
   back, mirror dead stack slots, write packets for rejected records, and look up config per record. Count records
   visited against packets linked first; that decides whether a bounds reject before RTPT is worth it.
3. **One packet decoder, whole packets** (psxport `gpu/ordering_table.cpp`, `gp0_record_tap.cpp`,
   `present/packet_chains.cpp`, `gp0_primitive_decode.cpp`, `replay_frame.cpp`): decode a node once into a
   `DrawPrimitive`, and look up places only for vertex words. The replay uses the same walker and drops the capture
   copy. It lands after plan 0219's GPU-register step.
4. **Weld without a sort** (psxport `PlaceWeld::weld`, about 6 Minsn).
5. **Native ports of the hottest interpreted guest functions.** The x86-64 host has no recompiler backend.
6. **Plan and encode on their own thread** (psxport plan 0219 item 4), last.

Each unit lands when the town and the Spyro 3 boot pictures are identical over two runs and the instruction count
falls by the unit's share.

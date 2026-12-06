---
id: 0074
title: The draw section's cost
status: in-progress
created: 2026-12-05
---

# 0074 — The draw section's cost

User, 2026-12-05, Fedora: Tomba 2 still runs very poorly (issue 0105), and Tomba 2 and optimization are the
main work.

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
   - Done (2026-12-06). `ViewClip::Projection`/`Pose` are read once per draw. `ViewClip::visible` returns empty when every
     point lies outside one plane, and cuts in a `ClipPolygon` (16 points in place, a named fault past that). A cut
     that keeps every point is skipped. `ShoreWater::latticeStrength` keeps each corner's strength while no record is
     gained or dropped (`revision_`); a moved lattice keeps the corners it shares with the last one. Survivors keep
     the same arithmetic in the same order. Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build, against main
     a63bc2fc (psxport 7275a4fe). Mean Minsn per logic frame, run-to-run spread 0.0%:
     - town (auto-skip boot): game-logic 52.5 to 46.4, replay 48.7 to 42.6, frame 182.7 to 170.4;
     - open water (the 141157 report's view, walked left from the start entry): game-logic 23.5 to 17.7, replay
       19.8 to 14.0, frame 85.7 to 74.0.

     Presents 200, 201, 400, 401 and 599 are byte-identical in all four runs of each scene.
2. **Ground and field emitters in host form** (`overlay_ground_gt3gt4.cpp`, `overlay_gt3gt4.cpp`, `model_packet.*`,
   the packet pool; psxport `cpu/gte.h`, `present/emit_memory.h`). They store GTE FLAG/OTZ to scratch and read them
   back, mirror dead stack slots, write packets for rejected records, and look up config per record. Count records
   visited against packets linked first; that decides whether a bounds reject before RTPT is worth it.
   - Count (2026-12-06, town, draw and replay together, per logic frame): the ground pair visits about 4,700 records
     and links 20%; 42% fail the backface gate, 38% the screen gate, 0.4% the GTE FLAG. The field pair visits about
     3,300 and links 34% (backface 41%, screen 25%). Off water the ground pair visits about 670 and links 31%.
   - No bounds reject before RTPT. A backface reject needs NCLIP, so RTPT runs first. An exact screen reject needs
     the projection it would skip. A conservative one would leave a different GTE state for the code after the list.
   - Done (2026-12-06). Both pairs run the guest's GTE work and gates in order. A record's packet words are written
     only once it passes every gate. The ground pair keeps its FLAG/OTZ scratchpad temps and its depth stack slots in
     host locals. `entityLoop` no longer stores its register spills. The draw window, the sea and fence settings,
     the shore and the ordering table are read once per list.

     Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build, against main b986912a (psxport d254d316). Mean Minsn
     per logic frame, spread at most 0.1%:
     - town: game-logic 38.6 to 34.2, replay 33.9 to 28.7, frame 154.0 to 144.3;
     - open water: game-logic 15.9 to 15.3, replay 11.8 to 11.1, frame 70.3 to 69.0.

     Presents 200, 201, 400, 401 and 599 are byte-identical in all four runs of each scene.
3. **One packet decoder, whole packets** (psxport `gpu/ordering_table.cpp`, `gp0_record_tap.cpp`,
   `present/packet_chains.cpp`, `gp0_primitive_decode.cpp`, `replay_frame.cpp`): decode a node once into a
   `DrawPrimitive`, and look up places only for vertex words. The replay uses the same walker and drops the capture
   copy. It lands after plan 0219's GPU-register step.
   - Done (2026-12-06, psxport 49f880bc). The OT walk hands each node to the device as one packet
     (`GpuDevice::gp0Packet`). The record tap decodes each whole drawing, fill, copy or environment command once from
     it and looks up places only for vertex words and a copy's rect words (`forEachPlacedWord`). Uploads, VRAM reads,
     interrupts, poly-lines and host entries keep the word path. The replay's chain walk looks up places the same way
     and no longer re-reads each word to find moved ones. Its capture still copies words, because the replay's guest
     writes are rolled back before the in-between is assembled.

     Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build, against main cf73e15 (psxport eb35e961). Town and open
     water are fresh states saved on main, because sea's states predate GPU state layout 14. Mean Minsn per logic frame:
     - town: game-logic 45.3 to 34.7, replay 40.1 to 27.9, other 10.6 to 9.6, frame 147.1 to 122.9;
     - open water: game-logic 20.4 to 14.3, replay 17.1 to 10.8, frame 70.2 to 57.4;
     - Spyro 3 boot: replay 38.9 to 38.1, present 80.9 to 80.2, frame 121.0 to 119.4.

     Presents are byte-identical across all four runs of each scene (town and open water 150-153, Spyro 3 1200-1203).
     `bench.py check`: the seven readback scenes differ in 0 pixels.
4. **Weld without a sort** (psxport `PlaceWeld::weld`, about 6 Minsn).
   - Done (2026-12-06). `PlaceWeld::weld` groups members by (site, model, pixel) in an open-addressed table sized
     to twice the members, sums each group's sub-pixel places, and gives every member of a group of two or more the
     same mean. Nothing is sorted.

     Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build, against main 6345ecec (psxport d254d316). Mean Minsn
     per logic frame, spread at most 0.3%; game-logic and replay do not change (the weld runs in present):
     - town: present 65.3 to 61.2, frame 143.5 to 139.3;
     - open water: present 33.4 to 31.4, frame 68.3 to 66.3;
     - Spyro 3 boot: present 94.7 to 92.4.

     Presents 200, 201, 400, 401 and 599 (Spyro 3: 1200-1203) are byte-identical in all four runs of each scene.
5. **The GTE projection and data port** (psxport `GteEngine::projectVertex`, `Gte::readData`; about 5% of the town's
   profile). RTPS/RTPT check the 44-bit accumulator after every partial sum. With every translation under 2^30 no
   partial sum can reach that bound, so the three rows are plain sums. The data-port read is a switch behind two
   out-of-line calls that native emitters make with a constant register.
   - Done (2026-12-06). `projectVertex` sums each row directly when all three translations are within ±2^30.
     The shifted translation then stays under 2^42 and three products under 2^32, so no partial sum reaches the 2^43
     bound. Any other translation takes the checked path. `Gte::readData` and `GteEngine::readData` are inline,
     and the SXY abort is a cold out-of-line call.

     Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build, against main 4ee51ad7, on layout-14 states the
     integrator saved on main (same route: auto-skip town; open water walked left off the cliff). Every run's log
     shows the state loaded and its last present written. Mean Minsn per logic frame, spread 0.0% on game-logic and
     replay:
     - town: game-logic 34.3 to 31.7, replay 27.9 to 25.3, frame 123.1 to 117.9;
     - open water: game-logic 13.7 to 13.2, replay 10.9 to 10.4, frame 58.0 to 57.1;
     - Spyro 3 boot: replay 38.1 to 37.0, present 79.6 to 78.6.

     Presents 200, 201, 400, 401 and 599 (Spyro 3: 1200-1203) are byte-identical in all four runs of each scene.
6. **Native ports of the hottest interpreted guest functions.** The x86-64 host has no recompiler backend.
   - Ranked (2026-12-06, town on main 19490228): guest instructions per logic frame are about 51K. Their shares: A00
     `FUN_8013F4DC` grid gather 21%, `FUN_800597AC` Tomba's matrix compose 5%, A00 `FUN_8012E8A8` substate edge 5%,
     `FUN_80099970` sequencer 2.5%, `FUN_80048360` slope shift 2%.
   - Landed (2026-12-06): the A00 grid gather runs natively after `GroundFootprint` opens its triangle, and the slope
     shift runs natively in `Collision`. Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build against main
     19490228 (psxport 024664dd). Mean Minsn per logic frame:
     - town: game-logic 32.1 to 30.1, frame 117.9 to 115.8;
     - open water: game-logic 13.9 to 13.1, frame 56.7 to 55.9.

     Presents 150-153 are byte-identical across all four runs of each scene. The Spyro 3 boot does not run this code.
   - Landed (2026-12-06): Tomba's body compose (`NodeXform::composeBody`, FUN_800597AC) and A00's part propagation
     (`NodeXform::propagateParts`, FUN_8012E8A8) run natively, each with its guest frame and spills; their GTE library
     callees run as the guest calls them. Same measurement against main d76308db: town game-logic 30.1 to 29.0, replay
     25.3 to 25.1, frame 115.8 to 114.5; open water game-logic 13.1 to 12.8, frame 55.9 to 55.3. Presents identical.
   - Done (2026-12-06). Not ported: `FUN_80099970` (the sequencer, 2.5% of the town's guest instructions, at most
     about 0.2 Minsn a frame) and the tail under 2% each are not worth a port.
7. **Plan and encode on their own thread** (psxport plan 0219 item 4), last.
   - Done (2026-12-06, psxport `render/present_worker.*`). The record present's plan, encode and submit run on the
     render thread, and the show waits for them at its own deadline, so no frame of latency is added. Ally, unpaced,
     ires 0, fps60, 3840x2160, two runs a build against main 7ff06b8c. Mean Minsn per logic frame:
     - town: guest-thread present 48.1 to 6.0 and frame 112.9 to 70.7, render thread 42.2, all threads 112.9;
     - open water: present 24.0 to 3.4 and frame 54.3 to 33.6, render thread 20.7, all threads 54.3;
     - Spyro 3 boot: present 78.0 to 48.9 and frame 116.1 to 87.0, render thread 29.0, all threads 116.1.

     Tomba's all-threads totals grow by 0.01 Minsn a frame (the hand-off and snapshots, about 4K instructions a
     present). Spyro 3's stay within spread. Presents are identical in all four runs of each scene.
8. **The planner's per-triangle cost** (psxport `RecordPlanner::Builder::addTriangle`, `WrittenMap`, `PlacedTriangles`;
   `record_raster_setup.cpp`, `record_raster_regions.h`, `vram_bitmap.h`).
   - Profile (2026-12-06, town, main 024664dd with unit 6, `instructions:u`): `addTriangle` was 11% of the process,
     about 3,500 shapes a record. Its samples fell in the gradient setup (two 64-bit divides per channel),
     `colourBits`' rounding and clamping, `clipPolygon`'s full cut (widescreen triangles crossing the image's edge),
     and `floorDivide`.
   - Done (2026-12-06). `clipPolygon` skips a side every corner lies inside, steps edges without a modulo and copies
     back only the corners kept. `colourBits` clamps once to [0, 65535] before rounding, with the same result for
     every input. `floorDivide` and `PlacedTriangles`' cell lookup shift for a power-of-two divisor (`>>` floors
     negatives). `VramBitmap::mark` sets its marked rows a word at a time. The shifts replace divides, so the
     instruction meter does not show their cycles.
     A reciprocal for the gradient divides was exact but cost about 17 instructions a quotient (present +2.4%), so it
     was dropped.

     Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build, against main 024664dd with psx-tomba 5f5cd163, on
     the layout-14 states. Every run's log shows the state loaded and its last present written. Mean Minsn per logic
     frame; game-logic and replay do not change (the planner runs in present):
     - town: present 49.9 to 48.3, frame 114.6 to 112.8;
     - open water: present 25.4 to 24.6, frame 55.9 to 54.8;
     - Spyro 3 boot: present 78.5 to 77.2.

     Presents 200, 201, 400, 401 and 599 (Spyro 3: 1200-1203) are byte-identical in all four runs of each scene.
9. **The draw section's emitters and the rest of the projection** (psxport `Gte`, `GteEngine`; the emitters in
   `overlay_ground_gt3gt4.cpp`, `overlay_gt3gt4.cpp`, `objlist_walk.cpp`, `tile_grid_layer.cpp`).
   - Profile (2026-12-06, town, frame-pointer build of main 134c6bff with psx-tomba 7d7525d, `instructions:u`): the
     ground `entityLoop` was 11.8% of the process, field `submitBlock` 9.7%, the object list walks 11.6% and the
     tile grid 5.5%. Under each, most of the self time sat in the GTE: `projectVertex` (6.5% of the process), the
     out-of-line `Gte`/`GteEngine` `writeData`, `readControl` and `Gte::projected` (about 5% together), then the
     store path (`Core::bookStore`, about 2.8%, bound by the `VertexPlaces` bitmap's cache misses).
   - Done (2026-12-06). The GTE data and control ports and `Gte::projected` are inline at their callers, so an
     emitter's constant register folds the port's switch; only a write to an SXY entry calls out, to place its word.
     The steady-vertices view position multiplies by the power-of-two step it used to divide by.
     Not changed, and why: the divider is the console's UNR seed and two Newton steps, whose quotient differs from
     an exact division for some inputs, so no cheaper form is exact. The place's one float divide (`H / z`) is the
     place itself. The remaining emitter time is guest-memory reads and the stores' booking, which every store needs.

     Ally, unpaced, ires 0, fps60, 3840x2160, two runs a build, against main 134c6bff with psx-tomba 7d7525d, on
     the layout-14 states. Every run's log shows the state loaded and its last present written. Mean Minsn per logic
     frame:
     - town: game-logic 28.6 to 26.9, replay 25.1 to 23.5, frame 70.8 to 67.5, all threads 113.2 to 109.9;
     - open water: game-logic 12.1 to 11.8, replay 10.3 to 10.0, frame 34.1 to 33.6;
     - Spyro 3 boot: replay 37.0 to 36.4, present 48.2 to 47.6, frame 86.3 to 85.1.

     The render thread does not change. Presents 200, 201, 400, 401 and 599 (Spyro 3: 1200-1203) are byte-identical in
     all four runs of each scene.
10. **The stores' booking** (psxport `Core::bookStore`, `VertexPlaces::forget`). Not taken (2026-12-06).
    - Profile (town, frame-pointer build of main 134c6bff, `cycles:u` and `L1-dcache-load-misses:u` sampled
      together): `bookStore` was 2.1% of cycles and 1.1% of L1 misses. Its hottest instruction was the bit test after
      the placed-slot bitmap load, about a quarter of its cycles, so about 0.5% of the process.
    - Layout: the bitmap is already as dense as it can be, one bit per guest word (64 KiB over main RAM). The packet
      pools' stores walk it in order, 512 words a line. The bit cannot share a line with the stored word: guest RAM is
      one contiguous array that every load, DMA and copy reads. A per-page "no places" summary would still be a load
      and a test in front of every store, and could save at most part of that 0.5%.
    - Three `perf stat -e cycles:u` runs of the town spread 1.7% (27.83 to 28.30 G cycles; instructions 0.2%), more
      than the whole bit test costs, so no change here can be shown to pay.

11. **The pump area's largest owners after the user's 2026-12-06 report** (issue 0105).
    - Profile (Ally, frame-pointer build of psxport a827e998 with psx-tomba a5779771, the pig lane's pump state with
      the player's settings at aspect 3, `instructions:u` split by thread). On the logic thread: the replay 33%, the
      ground `entityLoop` 16.5%, field `submitBlock` 16%, the object list walks 18%, `OpenSea` 7.3% (15% of it
      `memset`), the OT submit 12.5% (`HostPackets::draw` 38% of it), `FramePresenter::commit` 8% (`PlaceWeld::weld`
      29% of it, `decodePackets` 28%, the `RecordCluts` sort 13%). On the render thread `RecordPlanner::plan` was 74%.
    - Done (2026-12-06):
      - `HostPackets` keeps a bitmap of the OT nodes its selected root touches, so a node without one costs a bit test.
      - `PlaceWeld` grows its slots only when too few and clears only the ones a weld used.
      - `RecordCluts::collect` skips an entry equal to the one before it ahead of its sort.
      - `ClipPolygon`'s default constructor is user-provided, so `{}` no longer zeroes its 1.4 KB of points.
      - `enh_gate` remembers the keys it granted on each thread; the run mode is fixed at launch.
      - The ground and field GT3/GT4 records write each packet's words as one store (`EmitMemory::storeWords`): one
        forget, rollback note, attribution and executable-write notification per packet instead of per word. Each
        vertex keeps its place, and an armed store watch still sees one store per word.
    - Tried, not landed: a list-projection kernel for the same emitters. The camera was decoded once per list, RTPT
      ran on it, and the float places were deferred until a primitive survived its gates. Presents were identical, but
      game-logic and replay did not fall (12,463.6 to 12,475.5 and 10,274.6 to 10,291.7 Minsn over 400 frames).
      The GTE's share of the profile was inline attribution, not work the kernel could remove.
    - Not taken: decoding each native packet once and carrying it from `EmitMemory::storeWords` to the record tap and
      the replay's capture. In the normal-flag flat profile the whole decode path is about 4.5% of the process, about
      5.2 Minsn per logic frame: `decodePacketPrimitive` 1.09%, `Gp0RecordTap::onPacket` 0.96%, `recordPolygon`
      0.94%, `onGp0` 0.54%, `decodePackets` 0.42% and `PacketChainWalker::capture` 0.58%. Lookups and invalidation
      on later stores would keep part of that, so it cannot reach the 5 Minsn this needed.

    Ally, unpaced, ires 0, fps60, 3840x2160, 400 logic frames from the pump state with the player's settings at
    aspect 3, frame-pointer builds, two runs a build. Mean Minsn per logic frame, baseline to all of the above:
    - game-logic 31.3 to 29.4, present 7.3 to 6.6, replay 26.8 to 24.3, other 10.6 to 9.6;
    - the render thread 48.2 to 48.1, and all threads 125.8 to 119.6.

    The packet store alone took game-logic from 31.2 to 29.4 and replay from 25.7 to 24.3. Presents 150, 151, 300 and
    301 are byte-identical in every run of every build.

    Normal-flag builds (psxport ff9a60a9 with psx-tomba 13b05098, against psxport ba697d09 with psx-tomba 0390dabe),
    same state and settings, two runs a build. Mean Minsn per logic frame:
    - game-logic 29.9 to 28.2, replay 25.8 to 23.5;
    - present 7.1 to 6.4, other 10.2 to 9.2;
    - the render thread 47.3 to 47.3, and all threads 122.0 to 116.2.

    Presents 150, 151, 300 and 301 are the same four images in all four runs.

    Spyro 3 boot (1,400 frames, psxport main ff9a60a9 against these changes, three runs each): presents 1200-1203 are
    byte-identical in all six runs. Present stays within spread (28,031-28,265 against 28,199-28,629 Minsn), and
    replay moves 20,323.8 to 20,332.7.

Each unit lands when the town and the Spyro 3 boot pictures are identical over two runs and the instruction count
falls by the unit's share.

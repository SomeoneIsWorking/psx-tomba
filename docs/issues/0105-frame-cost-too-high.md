---
id: 0105
title: Frame cost too high
status: open
created: 2026-12-03
---

# 0105 — Frame cost too high

User, 2026-12-03 (device not named; the Ally install was updated just before): Tomba! 2 still performs
terribly. Reported after plan 0073 (sun shadows from GPU-resident meshes, psx-tomba 3e8d6eb7) landed.

User, 2026-12-04, on Fedora (this desktop): the slowdown happened with nothing else running, and this
machine is not too weak for a 30-year-old game with slightly improved graphics. The device is the Fedora
desktop, idle. The port's per-frame overhead is the defect, not the host.

User, 2026-12-04, Fedora: whatever it takes is in scope, with no time limit, up to
porting the entire game. The fix is not bounded to small cuts: any layer the cost needs removed is in scope,
up to native ports of the guest code.

User, 2026-12-04, Fedora, after the 4% planner and journal cuts were reported: the result is very upsetting. A day
of small cuts left the game about as slow as reported; the structural fix is owed, not more measurement.

User, 2026-12-04, Fedora: tweaking knobs and remeasuring is not working on
the fundamental problem. No more trims and remeasures: the work is removing the layers that make a PS1 frame cost
235 Minsn when the guest's own code is under 5% of it.

User, 2026-12-04, Fedora, after plan 0219 was written: still no real work. Plans and reports are not
work; code lands.

User, 2026-12-04, Fedora, after the planner walk was removed: continue. The next layer is plan 0219 step 1, the one
emit path.

User, 2026-12-05 (device not named), after the replay's packet pools stopped being journaled: continue. Next:
Beetle fed only when its pixels are needed, the record decoding the draw state itself (plan 0219 step 1).

User, 2026-12-05, on the Ally refusing perf call graphs: asked whether the framework could report them Planned as
psxport plan 0220 (scoped work meter). Same day: asked whether Beetle's hardware renderer
could replace the software rasterizer

User, 2026-12-05, Fedora busy with another title: work on this, running on the Ally while this PC is busy
with AstroBot. The work is psxport plan 0219's software-rasterizer steps, from step 1 (count the reads of drawn
pixels); builds and runs go to the Ally.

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

2026-12-04: the write journal keeps word-sized stores inline (psxport 9d4e7981, replay 57 to 54) and the planner
keeps a triangle's covered rows as one area, rejected, marked and bounded once (psxport 926bfc93, present 91 to
81); plans are identical record for record on the town and on the Spyro 3 boot. Town now 235 Minsn per logic frame.

Paced from all 33 bug-report states here (hidden window, player's settings): every state that loads presents
every vblank on a quiet host (p99 17 ms); the one run with 9% missed (egg state) was taken while other agents
loaded the host and presents every vblank when rerun. Sun shadows on or off change nothing. The seaside shows GPU
time p50 10 ms per present (record draw 8.6 ms for 2.4k triangles, 31 Mpx shaded, 10 target syncs), the sea
itself about 1 ms; GPU milliseconds on an unloaded, clock-managed GPU are not a load-independent unit, so this is
noted, not yet a cause. The player's own run on this desktop has not been captured since the log was reset.

2026-12-04: the planner no longer walks triangles row by row (psxport 70fa5a54, b8a9bb37, plan 0219 step 2).
Measured on the Ally, judgement settings, unpaced, two runs a build: the town's present phase 96.5 to 68.2 Minsn
per logic frame, game-logic 59.8 to 54.5, replay 56.6 to 53.5; pictures byte-identical to the build before.

2026-12-04: a replay puts the packet pools back as one copy rather than journaling each store (plan 0219 step 1,
first piece): replay 53.5 to 50.9 Minsn per logic frame, pictures identical.
2026-12-05: the scratchpad and the stack below sp go back as one copy each (they took about two thirds of the
stores a replay still logged): replay 50.9 to 49.8, Spyro 3 boot 45.1 to 44.6; pictures identical on both.

The work meter (psxport plan 0220) splits the town per logic frame: the ordering-table walk into Beetle and the
record tap 36.7 Minsn, the two record plans 44.0, the record encode 12.6, the record commit 11.3.

1. Record planner, about 20% across both plans: addTriangle's per-triangle setup and placement now outweigh its
   row loop.
2. Per-store bookkeeping on every guest store (`Core::bookStore`, `writeGuestMemory`, `notifyExecutableWrite`,
   `VertexPlaces`, `OwnerLedger`), about 9%.
3. The GP0 submit feeding Beetle's deferred device and the record tap for every command, about 10%.
4. GTE through Beetle (`GTE_BindState`/`ReadCR`/`WriteDR` per op), about 8%.
5. The present phase (both plans and the GPU encode, 81 Minsn) runs on the guest thread. Running the record
   rasterizer on its own thread would take it off the frame's critical path; the presenter reads live `Core`
   state and SDL_GPU keeps swapchain work on the window's thread, so this is a restructure of
   `FramePresenter`/`RecordRasterizer`, not a cut.

## Transcripts (2026-12-05)

Still open. The user's last words on it (2026-12-04 and 2026-12-05, above) ask for the work to continue; no message
says the performance is now good. Fan-out agents are working plan 0219's pieces (planner, GTE, GP0 path) on
`fan/*` branches not yet on main.

## User, 2026-12-05, Fedora

The user reports Tomba 2 still runs terribly (after plan 0219 steps 1-7 landed; the branches for the GTE, emit path, planner and
GPU registers were still landing).

## Lead, 2026-12-06 (Ally, unpaced, ires 0, fps60, 3840x2160, host load about 21)

While checking issue 0115 an agent saw the run fall to about 6 fps once the village sign's prompt and the Save
screen's outline text appeared, and one 4K PNG screenshot then tripped the stuck-frame watchdog. Not measured
in instructions and the host was loaded; outline text drawing (psxport `runtime/psx/present/outline_text.cpp`) is the
first suspect to count with `PSXPORT_DEBUG=perf` on those two screens.

## Plan 0219 branches landing (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

Median Minsn per logic frame on a town state main saved (auto-skip boot), two runs each, pictures identical to main:
- psxport GTE engine (Beetle's gte.c out of the product): game-logic 54.0 to 50.9, replay 49.8 to 46.7, frame 186.6
  to 180.4.
- psxport guest store and load path, and the pass's spent pool places (psx-tomba `rotatePacketPool`): game-logic 50.9
  to 44.6, replay 46.7 to 39.3, frame 180.4 to 165.7.
- psxport record planner (each shape placed once, grids without a hash map; Fedora 45 build): present 66.6 to 55.1, frame 167.8 to
  157.3; game-logic and replay unchanged.
- psxport GPU registers written from psx-spx, gpu.c out of the product (auto-skip boot to the town, since states
  from GPU layout 13 no longer load): other 12.6 to 10.6, frame 148.9 to 146.8.

## Plan 0074 unit 1, OpenSea clips only what the view shows (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

`OpenSea` reads the view once per draw. It rejects a polygon wholly outside one view plane before cutting, clips in a
fixed in-place polygon, and keeps the shore lattice's strengths while the shore records hold. Two runs a build
against main, mean Minsn per logic frame, spread 0.0%, presents byte-identical:
- town: game-logic 52.5 to 46.4, replay 48.7 to 42.6, frame 182.7 to 170.4;
- open water off the town's cliff: game-logic 23.5 to 17.7, replay 19.8 to 14.0, frame 85.7 to 74.0.

One run was killed by the stuck-frame watchdog while it wrote a 4K PNG present shot on a loaded host. That is the lead
above; the rerun matched.

## Plan 0074 unit 2, ground and field emitters in host form (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

A rejected ground or field record leaves the packet pool untouched; most records are rejected (the town's ground pair
links 20%). The ground pair keeps its scratchpad and stack temps in host locals and reads its settings once per list.
Two runs a build against main, mean Minsn per logic frame, presents byte-identical:
- town: game-logic 38.6 to 34.2, replay 33.9 to 28.7, frame 154.0 to 144.3;
- open water: game-logic 15.9 to 15.3, replay 11.8 to 11.1, frame 70.3 to 69.0.

The Ally's gamescope restart removed the `wayland-1` socket. A hidden window under `gamescope-0` never gets a
swapchain image and trips the watchdog, so these runs use `SDL_VIDEO_DRIVER=offscreen`.

## Plan 0074 unit 3, one packet decoder (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The ordering-table walk sends each node as one packet. Each whole command is decoded once, and places are looked up
only for vertex words, in the real draw and in the replay's chain walk (psxport 49f880bc). Two runs a build against
main, mean Minsn per logic frame, presents byte-identical:
- town: game-logic 45.3 to 34.7, replay 40.1 to 27.9, frame 147.1 to 122.9;
- open water: game-logic 20.4 to 14.3, replay 17.1 to 10.8, frame 70.2 to 57.4;
- Spyro 3 boot: frame 121.0 to 119.4.

## Plan 0074 unit 6, native ports of the hottest guest functions (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The town runs about 51K guest instructions a logic frame. Four of its hottest interpreted functions now run natively:
A00's grid gather (21% of them), Tomba's body compose, A00's part propagation and the collision slope shift. Two runs
a build against main 19490228, mean Minsn per logic frame, presents byte-identical:
- town: game-logic 32.1 to 29.0, frame 117.9 to 114.5;
- open water: game-logic 13.9 to 12.8, frame 56.7 to 55.3.

## Plan 0074 unit 4, weld without a sort (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The present weld groups shared vertices in a hash table instead of sorting every vertex. Two runs a build against
main, mean Minsn per logic frame, presents byte-identical:
- town: present 65.3 to 61.2, frame 143.5 to 139.3;
- open water: present 33.4 to 31.4, frame 68.3 to 66.3;
- Spyro 3 boot: present 94.7 to 92.4.

Measurement runs set `PSXPORT_WATCHDOG=0`. With the Ally's load average about 32, every 4K PNG present shot outlasted
the 3 s stuck-frame timeout.

## Outline text on the sign and Save screens, measured (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The lead above, counted. New Game boot, then `spot 0 0 1 10354 -1012 3968` (the village sign, its prompt showing),
`spot 0 0 1 10754 -1012 3968` (the same path past the sign, no prompt) and `spot 0 0 1 4330 -1052 3968` then up, circle,
circle, cross (the Save screen's slot page); 300 logic frames each after the screen settles, two runs each, psx-tomba
b2e41f9d with psxport 501ff1b5. Median Minsn per logic frame, GPU work per present:
- sign with prompt: frame 102.6 / 101.7 (game-logic 30.0, present 34.9 / 34.0, replay 26.4 / 26.3); 382 draws, 25
  syncs, 31.1 M pixels;
- past the sign, no prompt: frame 94.0 / 94.0 (game-logic 28.6, present 30.4, replay 24.5); 351 draws, 19 syncs,
  30.4 M pixels. The two views differ in scenery as well as in the prompt;
- Save screen: frame 17.7 / 17.6 (game-logic 4.8, present 5.4 / 5.3, replay 2.1); 8 draws, 6.1 M pixels.

Outline text is not what made these screens slow. The Save screen is the cheapest gameplay screen measured in this
issue, and the sign's frame is below the town's. A `perf record -e instructions:u` of each screen puts the outline
text code at 0.8% of the process at the sign (`readGlyph` 0.5%, `CropLayers::glyphFont` 0.25%) and 7% on the Save
screen (`readGlyph` 5.6%, `markGlyphs` 1.0%). No atlas was rebuilt or uploaded per frame (27 atlas generations over a
whole run, all as fields landed) and no font page was read back from the GPU. The 6 fps of the lead was the loaded
host: the same Ally reached a load average of 129 an hour later and killed every run with the watchdog.

The needless part was `readGlyph`: each frame that drew text re-read every glyph it had drawn so far to learn whether
any had changed. psxport 408463be compares the font's page whole first (plan 0207): Save screen present 5.40 / 5.27 to
4.80 / 4.78, frame 17.7 / 17.6 to 17.1 / 17.0; the sign's prompt and the Save screen byte-identical across the four
runs. Left: `markGlyphs`' glyph tagging, about 1% of the Save screen.

## Plan 0074 unit 5, the GTE projection and data port (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

RTPS/RTPT sum each row without a 44-bit check per partial sum when no translation can reach the bound. Native GTE
data reads are inline. Two runs a build against main 4ee51ad7, on the integrator's layout-14 states; each log shows
the state loaded and the last present written. Mean Minsn per logic frame, presents byte-identical:
- town: game-logic 34.3 to 31.7, replay 27.9 to 25.3, frame 123.1 to 117.9;
- open water: game-logic 13.7 to 13.2, replay 10.9 to 10.4, frame 58.0 to 57.1;
- Spyro 3 boot: replay 38.1 to 37.0, present 79.6 to 78.6.

## Plan 0074 unit 8, the planner's per-triangle cost (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The planner's clip skips the sides a triangle does not cross, and colour rounding clamps once. Power-of-two cell and
scale divides shift (cycles the instruction meter does not show). Two runs a build against main, on layout-14 states,
each log showing the state loaded and the last present written. Mean Minsn per logic frame, presents byte-identical:
- town: present 49.9 to 48.3, frame 114.6 to 112.8;
- open water: present 25.4 to 24.6, frame 55.9 to 54.8;
- Spyro 3 boot: present 78.5 to 77.2.

## Plan 0074 unit 7, plan and encode on the render thread (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The record present's plan, encode and submit moved off the guest thread (psxport `render/present_worker.*`). Two
runs a build against main 7ff06b8c, mean Minsn per logic frame on the guest thread and the render thread: town frame
112.9 to 70.7 with the render thread 42.2; open water frame 54.3 to 33.6 with the render thread 20.7. All threads
together grow 0.01 a frame. No frame of latency is added, and presents are identical.

## Plan 0074 unit 9, the draw section's emitters and the projection (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The GTE register ports and `Gte::projected` are inline at the emitters that call them. Two runs a build against
main 134c6bff with psx-tomba 7d7525d, on layout-14 states, each log showing the state loaded and the last present
written. Mean Minsn per logic frame, presents byte-identical:
- town: game-logic 28.6 to 26.9, replay 25.1 to 23.5, frame 70.8 to 67.5;
- open water: game-logic 12.1 to 11.8, replay 10.3 to 10.0, frame 34.1 to 33.6;
- Spyro 3 boot: replay 37.0 to 36.4, frame 86.3 to 85.1.

## User, 2026-12-06

The user still finds the port too demanding regardless of system load. Performance comes first. The
operator measured the water-pump area on the Ally (installed player build, main 9432e6ea with psxport a827e998,
hidden, unpaced, standing still, 400 logic frames, better water off), p50 Minsn per logic frame:
- every enhancement off, fps60 off: game-logic 22.8, present 0.6, other 5.6, render thread 11.4, all threads 41.4
  (2.6 k triangles and about 400 draws a present);
- every enhancement off, fps60 on: game-logic 22.8, present 3.5, replay 17.8, other 5.6, render thread 22.5, all
  threads 73.4;
- the player's settings: game-logic 25.7, replay 21.2, present 5.2, other 8.0, render thread 28.8, all threads 90.2.

The guest executor runs about 30 K guest instructions a logic frame, so nearly all of game-logic is native code: the
native ports and owners cost about 20 times the guest work they replace. The replay costs nearly as much as the
logic, and the render thread spends about 4,000 instructions a triangle.

## Plan 0074 unit 11, the pump area (2026-12-06, Ally, unpaced, ires 0, fps60, 3840x2160)

The changes are host packets looked up only at marked nodes, weld and CLUT bookkeeping, no zero-fill of clip
polygons, and cached enhancement gates. The ground and field emitters also write each packet as one store. On the
pump state with the player's settings at aspect 3, mean Minsn per logic frame went:
- game-logic 31.3 to 29.4;
- replay 26.8 to 24.3;
- present 7.3 to 6.6;
- all threads 125.8 to 119.6.

Presents are byte-identical. The render thread (48 Minsn, three quarters of it in `RecordPlanner::plan`) did not
change, and it is now the largest single owner.

## The guest on x86-64 (2026-12-09, Fedora, unpaced, ires 0, fps60, 3840x2160)

Profile of game-logic on the pump state (`scratch/logiccost/`, made from the report's pad replay at frame 1482): the
draw section about 38%, the object list 27% (mostly guest actor code), SPU catch-up from `AreaSlots` 13%, and the
interpreter about 27% of all of it. On x86-64 the guest ran on the interpreter, about 200 host instructions a guest
one, because the recompiler had only an ARM64 backend. psxport now translates on x86-64 as well, and stores to
words no translated block was read from skip the invalidation owner. Mean Minsn per logic frame over 400 frames, two
runs each (spread 0.0%): game-logic 18.50 to 16.24, replay 12.95 to 12.71, audio 0.82 to 0.42, frame 40.12 to 37.20,
all threads 57.80 to 54.87. RAM, scratchpad and presents 300/301 are identical to the interpreter build.

Left in game-logic: the native draw section (projection, `EmitMemory` reads, packet stores through `bookStore`), the
native actors, and the SPU catch-up the area slots' voice reads trigger, which is audio work charged to logic.


## The render thread's per-triangle cost (2026-12-09, Fedora, unpaced, ires 0, fps60, 3840x2160)

Pump state (`scratch/plancost/`, the player's settings at aspect 3), two runs a build against main, run totals per
logic frame, spread 0.0%: render thread 51.05 Minsn, about 4,880 host instructions per drawn triangle (two plans a
logic frame, about 3,770 triangles and 4,100 shapes each). No single step makes that: the planner is about 70% of the
thread, spread over interpolant setup and corner fill (a third of it), the placed-triangle sets for depth groups and
blend syncs (a fifth), shape and rect copies and the written/read maps; SDL_GPU and RADV take a quarter (943 draws and
775 pipeline binds a present; the SDL fork's Vulkan backend rewrites descriptor sets after each pipeline bind, about
9% of the thread). Nothing on it scales with the internal scale.

psxport d60b1c1c removes two causes at their owners: a triangle sets up its interpolants only once it reaches a plane,
and a written-map ask that meets none of the map's 16-pixel tiles no longer flushes every pending write into the row
bitmap and walks its rows (one plan in two did so for 2,297 of 3,001 texture reads). Render thread 51.05 to 48.99
Minsn per logic frame (4,877 to 4,681 instructions a triangle); Spyro 3 boot 30.61 to 30.26. Presents 300 and 301
(and Spyro 3 1200-1203) byte-identical to main in every run; draws, syncs and triangles unchanged. Psxport plan 0219
lists what is left on this thread: the descriptor-set rewrite in the SDL fork, one shared `Placed` store for both
sets, shapes built in place.

The SDL fork's Vulkan backend no longer rewrites and re-binds the descriptor sets on a pipeline switch when the new
pipeline's set layouts match (SDL 53138c26, pinned by psxport). Same recipe, two runs a build against main, run totals
per logic frame, spread under 0.01%: render thread 48.98 to 44.30 Minsn, all threads 119.58 to 114.90; Spyro 3 boot
render thread 30.25 to 28.64. Presents 300 and 301, RAM, and Spyro 3 1200-1203 byte-identical to main in every run
(`scratch/sdldesc/`).

psxport (planner2) does the two restructures plan 0219 named. Each plan places a shape's triangles once into one
`PlacedStore`, and both sets (depth groups, blend syncs) refer to them by index. An uncut triangle or a rect places
from whole pixels without rounding. Shapes are built in place in `plan.shapes` rather than staged and copied. Two
runs a build against main 1da11f85+fc73ceae, run totals per logic frame. Render thread 49.05 to 48.98 Minsn on the
pump state (4,687 to 4,680 instructions a triangle, spread 0.002%), and 30.32 to 30.16 on the Spyro 3 boot (2,815
to 2,800). Presents 300/301 here and Spyro 3 1200-1203 are byte-identical to main in all four runs. Draws, binds,
syncs and triangles are unchanged. At ires 1 the thread is 47.86, so it does not grow with the scale.
Rebased on psxport's SDL pin (a3e37c37, the descriptor-set fix), the pump state's render thread is 44.29 Minsn.
Presents 300/301 are identical in two runs.

The gain is about a tenth of the estimate. Placing and copying were never most of the set work: a plan makes about
1,700 grid queries and 14,000 candidate interior tests (`record_plan`), and the tests themselves are the cost. Storing
each placed triangle's edge steps and reach once saved 0.005 Minsn a frame and was dropped.
By instruction samples on the new build, `addTriangle` (interpolant setup, perspective weights and the corner
colours, all in doubles) is now about a quarter of the thread. The set queries are about a sixth.
Those two are what is left (evidence: `scratch/planner2/`).

psxport (addtri) rewrites `addTriangle`'s setup at its owner. All of it is exact: channel slopes from shared
edges, level channels and flat colours set once, uncut perspective corners from their own vertex, the uncut test in
integers, no libm floor calls, flags instead of whole ops. The set queries test bounds inline. Two runs a build against
main 1f5af2f1, run totals per logic frame, spread 0.05%: render thread 44.28 to 42.16 Minsn on a pump state (new,
from the pig report's `repro.pad` at present 1490, `scratch/addtri/`), Spyro 3 boot 28.57 to 26.60. Presents
300/301 and Spyro 3 1200-1203 are byte-identical to main in all runs. `addTriangle` is still about a quarter of the
thread, now about 11 Minsn a frame: per-corner planes in doubles, clipping of cut triangles and the channel
divisions. Plan 0219 has the details.

## Whole-frame ranking and the open sea's hidden tiles (2026-12-09, Fedora, unpaced, ires 0, fps60, 3840x2160)

Main (psx-tomba 9fa8f9f6, psxport 07898ed2), the player's settings at aspect 3, 400 logic frames, two runs a scene,
mean Minsn per logic frame (spread under 0.05%): the pump state, open water (walked left from `door 0 0`) and the
village's busy middle (`spot 0 0 1 6780 -905 3968`), states and scripts in `scratch/cost3/`.

| phase | pump | open water | busy |
|---|---|---|---|
| render thread | 42.17 | 16.76 | 40.75 |
| game-logic | 28.63 | 11.80 | 28.64 |
| replay | 25.20 | 9.35 | 25.68 |
| other (OT walk) | 9.56 | 4.79 | 9.66 |
| present | 6.72 | 2.74 | 6.75 |
| all threads | 112.74 | 45.96 | 111.94 |

Guest code is under 1% of the guest thread: game-logic and replay are native code. Per-override meters (diagnostic,
not landed) put the pump's real field draw at 20.2 Minsn and its replay at 19.9 plus 3.0 for the chain capture, so
the draw section, run twice, is most of both phases. Its largest owners per logic frame: A00's ground entity loop
12.5 (about 2,770 records a draw at about 2,250 host instructions each; 46% face away and 31% fall off screen after
their RTPT), the field-object GT3/GT4 pair 14.2, and `OpenSea` 6.5, the same in every scene whether the sea shows
or not.

The cause there: `OpenSea::nearSea` built, placed and clipped all three layers (seabed, fade, caustics) of every
tile within the detail radius, about 700 a draw, and asked the shore lattice's strength at every corner; the view
showed about 145 of them. A tile whose box between surface and seabed lies wholly past one bound of the view
(`ViewClip::outside`, the test `visible` already rejects by) is now skipped before any of that. Two runs a build,
presents 300 and 301 byte-identical to main in all twelve runs, mean Minsn per logic frame:
- pump: game-logic 28.63 to 27.42, replay 25.20 to 23.99, all threads 112.74 to 110.32;
- open water: game-logic 11.80 to 10.59, replay 9.35 to 8.15, all threads 45.96 to 43.52;
- busy: game-logic 28.64 to 27.43, replay 25.68 to 24.48, all threads 111.94 to 109.53.

Next by size: the ground entity loop's per-record cost, then the field-object pair; the render thread's
`addTriangle` (psxport plan 0219).

## The ground loop's and field objects' projections (2026-12-09, Fedora, unpaced, ires 0, fps60, 3840x2160)

Per-stage meters on the ground leaves (diagnostic, not landed; busy state, both draws) split a record's cost into the
RTPT and backface test every record pays (about 7.8 Minsn a frame, 5,510 records at about 1,400 instructions), the
cull with GT4's RTPS (1.6), the packet (1.8), the OT link (0.7) and `ShoreWater::note` (1.05). Nothing runs before the
backface and screen tests that they do not need, so the order stays; the cost is the projection itself. A village
cell's records repeat each corner about 3.6 times (9,165 projections to 2,525 distinct vertices a loop).
`ShoreWater::note` read the whole record (17 halfword reads) for every drawn record before checking its CLUT and page.

Fixes: the ground and field-object leaves open psxport's `ProjectionMemoScope`, so a corner projected again under the
same camera and screen registers takes its results (MAC, IR, SZ, SXY, FLAG bits, place) from the GTE's memo, bit for
bit; `ShoreWater::note` checks the CLUT and page before reading the record. Two runs a build against main (psx-tomba
ae97a3c1, psxport f5793c7f), mean Minsn per logic frame, spread under 0.02%, presents 300 and 301 byte-identical to
main in all twelve runs:
- pump: game-logic 27.42 to 24.41, replay 23.99 to 20.68, all threads 110.32 to 104.01;
- open water: game-logic 10.59 to 10.26, replay 8.15 to 7.72, all threads 43.53 to 42.77;
- busy: game-logic 27.43 to 24.36, replay 24.48 to 21.10, all threads 109.52 to 103.09.

On busy the steps were: the shore check 0.32 a phase, the ground memo 1.3, the field-object memo with inline guest
reads 1.2 to 1.5, the three-corner apply 0.28. At ires 1 game-logic and replay are unchanged (24.36, 21.10).
Evidence: `scratch/ground/summary.txt`. Next: the packet and link stores (about 1,400 and 500 instructions a drawn
record, mostly store bookkeeping), then the render thread's `addTriangle` (psxport plan 0219).

## The packet and link stores (2026-12-09, Fedora, unpaced, ires 0, fps60, 3840x2160)

An instruction profile of the busy state put the guest store path (psxport `Core::writeGuestMemory`, `bookStore`,
`VertexPlaces::note`, the invalidation owner) at about 7 Minsn a logic frame. Every packet's burst write reached the
recompiler's `invalidateRam` (622,044 notices in 400 frames, none dropping a block): `Core::mem_write` skipped the
code-word test single stores take. psxport now tests the burst's words against the code bitmap before notifying,
inlines the per-store bookkeeping and stops calling the place table's allocator per vertex (psxport plan 0219).
Two runs a build against main (psx-tomba 90cfbb61, psxport 9166948f), mean Minsn per logic frame, spread under 0.01%,
presents 300 and 301 and guest RAM at the last frame byte-identical to main in all twelve runs:
- pump: game-logic 24.41 to 23.28, replay 20.68 to 19.94, all threads 104.02 to 102.06;
- open water: game-logic 10.26 to 9.99, replay 7.72 to 7.41, all threads 42.76 to 42.15;
- busy: game-logic 24.36 to 23.22, replay 21.10 to 20.35, all threads 103.13 to 101.12.

A warp from the busy state to Coal-Mining Town drops the same 27 translated blocks on both builds, RAM identical at
frame 903. What remains of a store is its bookkeeping (vertex-place forget, rollback and debug gates, about 75 host
instructions) and the 68-byte place each packet vertex keeps. Evidence: `scratch/stores/summary.txt`. Next: the
render thread's `addTriangle` (40.7 Minsn on busy, psxport plan 0219), then the place weld and `placeWords` the OT
walk pays per packet.

## The ordering-table walk (2026-12-09, Fedora, unpaced, ires 0, fps60, 3840x2160)

Temporary per-stage meters in psxport's `submitOrderingTable` split the pump state's walk (the "other" phase, 9.5
Minsn a logic frame): the record tap's per-command decode and record about 4.2, the host packets (sea, sky, HUD) about
2.7, place lookups about 1.3, slot and node bookkeeping about 0.6; the place weld at the seal is another 0.85 in the
present phase. Host packets were framed word by word with a 64-byte place built per word, a quad's places were found
by decoding its command twice, and each lookup copied the noted place. psxport now frames host packets as packets
with their own places, looks a command's places up once by pointer, marks both VRAM bitmaps in one pass, builds
record entries in place and stops clearing the weld's table (psxport plan 0219). Two runs a build against main
(psx-tomba dfaf405b, psxport 8ed474d8), mean Minsn per logic frame, spread under 0.3%, presents 300 and 301 and guest
RAM at the last frame byte-identical to main in all twelve runs:
- pump: other 9.51 to 8.48, present 6.72 to 6.59, all threads 102.06 to 100.90;
- open water: other 4.74 to 3.98, present 2.73 to 2.68, all threads 42.13 to 41.32;
- busy: other 9.61 to 8.54, present 6.77 to 6.63, all threads 101.15 to 99.95.

At ires 1 the pump's other phase is unchanged (8.48). Evidence: `scratch/otwalk/summary.txt`. Next: the render
thread's `addTriangle` (about 11 Minsn a frame, psxport plan 0219); in the walk what remains is `recordPolygon` and
`onPacket` (about 0.85 each) and the weld (about 1.15 over the seal and the in-betweens).

## The vertex place table and `addTriangle`'s corners (2026-12-09, Fedora, unpaced, ires 0, fps60, 3840x2160)

Each placed word in psxport's `VertexPlaces` kept 68 bytes, 20 of them a translation depth unit that only a CTC2 of
TRZ reads (Spyro's moby list); it now keeps the 48 bytes the stores, walk, replay and record read, with translations
in their own array (table 35.7 to 25.2 MB; flat in instructions). The render thread's `addTriangle` takes a colour
channel's corner values from its exact fixed form by integer arithmetic, takes whole texel limits whole and skips a
clip test its caller already failed (psxport plan 0219). Two runs a build against main (psx-tomba cc929b6e, psxport
51a2c7b1), mean Minsn per logic frame, spread under 0.1% except the present phase (about 1% between builds of the
same code), presents 300 and 301 and guest RAM at the last frame byte-identical to main in all runs:
- pump: render thread 42.15 to 41.85, all threads 100.93 to 100.61;
- open water: render thread 16.75 to 16.63, all threads 41.29 to 41.20;
- busy: render thread 40.72 to 40.44, all threads 99.94 to 99.63.

At ires 1 the pump's render thread falls by the same 0.32. Evidence: `scratch/places/summary.txt`. Next: what is left
in `addTriangle` is its 64-bit slope divisions, the cut path's doubles and the per-corner depth's divisions by the
scale, all exact as they stand; the larger render-thread items are `addPolygon`'s vertex scaling and the placed
triangles' overlap tests (`PlacedTriangles::meets`).

## Copies per present (2026-12-10, Fedora, unpaced, ires 0, fps60, 3840x2160)

User, 2026-12-10, on the Ally: performance is poor. Copies were the GPU's largest waste: more pixels copied
than drawn each present. Two psxport causes, removed in psxport issue 0230. A batch's written area was one bounding
rect, so a texture page written at x 1024 beside the 320-column buffer made every before, in-between and snapshot
copy 1024 columns wide. A margin canvas also took the image's buffer columns in a copy after every present. Median per
record present, before → after; draws, syncs and shaded pixels unchanged:
- Coal-Mining Town (2/0): copied 28.5 → 12.3 Mpx, copies 12 → 9, syncs 1, draws 9, shaded 13.6 Mpx;
- fishermen's shore and sea (0/0): copied 59.0 → 6.5 Mpx, copies 39 → 13, syncs 26, draws 606, shaded 23.1 Mpx;
- forest entrance (6/0): copied 17.4 → 7.7 Mpx, copies 9 → 8, syncs 2, draws 13, shaded 21.3 Mpx;
- Pipe Area, fire (1/0): copied 22.2 → 10.8 Mpx, copies 13 → 9, syncs 3, draws 12, shaded 13.8 Mpx;
- Waterfall of the Heavens (0/1): copied 50.1 → 11.4 Mpx, copies 26 → 15, syncs 6, draws 211, shaded 25.1 Mpx.

In each scene the present after the window and four presents past it are byte-identical to main, over two runs a
build. Evidence: `scratch/copies/` (`identity.txt`, `summary.py`, `run.py`). What is left is one buffer per record
for `before` and the in-between seed, and the town, fire and falls snapshot refreshes of texture pages a record
writes and then samples (psxport 0230). Not measured on the Ally.

## The sky op's clouds (2026-12-24, Ally and Fedora, unpaced, fps60)

Measured with a copy of the player's settings (ires 0, better water and fire, visual pack, 1080p sink) on the Ally, on
mains at the `balanced` profile, alone in its queue: main ran 29 to 30 logic frames a second at the pump, 29 to 30 at
the busy state and 33 to 37 at the open water, against the 30 the game needs. The GPU was the limit there (98% busy;
the two busiest threads at 45% and 28% of a core), 14 to 15 ms a present, of which 13.8 to 15.0 the record draw. With
Sea and Sky off the pump ran at 67. Main's CPU cost in Minsn a logic frame (Fedora, 3840x2160 sink): pump 115.8, busy
135.2, water 64.4, up from 100.9, 99.95 and 41.3 on 2026-12-09.

Cause: the sky op shades the whole screen per pixel, and every pixel, ground and sea included, tested each of the 48
cloud puffs with its own sines and cosines. Fix (psxport `SkyPuffReach`): the plan marks the 8-pixel screen columns and
rows each puff's bounding sphere can show in, and a pixel visits only the puffs both its column and its row name. Main
→ after, two alternating rounds:
- logic frames a second: pump 29.0 / 30.2 → 50.5 / 46.8, busy 28.6 / 30.0 → 45.3 / 41.4, water 37.1 / 33.2 →
  55.7 / 58.9;
- record draw with `gputime`, one run: pump 14.5 → 9.7 ms a present, busy 15.0 → 9.5, water 13.8 → 7.2.

The CPU cost is unchanged (within 0.1 Minsn). Presents 300/301 and guest RAM are byte-identical to main at the pump,
busy, water, Coal-Mining Town and boss states over two runs, once more with the player's settings, and in twelve
pictures while Tomba walks from the pump, busy and water states, two runs. All pictures were compared on Fedora.

What is left on the Ally: with the sky and sea off the record draw is 5.3 ms at the pump and 2.4 at the water, so they
still cost about 2 and 5 ms, part of it sky under the ground drawn over it. At the pump and busy states no GPU or
thread is full any more, so the CPU side counts again. The largest CPU layer there is the render thread's plan (about
a third of all threads).

Dead end: one planned op for a whole layer of the open sea's triangles saved 2.7 Minsn of the pump's 115.8, not the 9
to 10 estimated. The sea is depth-tested (`OpenSea::markDepth`), so the planner still has to take each triangle apart;
the 600 lines were not landed.

2026-12-25: the records were read again and nothing was measured or changed. Several passes have already cut `addTriangle` and the overlap tests, the
last of them by 0.3 Minsn of 42. A larger gain needs a design change in psxport (plan 0219): fewer triangles planned, or an in-between reusing its
frame's plan.

---
id: 0091
title: Real shadows draw lines, and cost too much
status: resolved
created: 2026-12-02
---

# 0091 — Real shadows draw lines, and cost too much

User, 2026-12-02, Ally (report `20261202-141157`, pad frame 7489): "shadows have umm idk what this is called like
lines also shadows have huge perf hit and overall perf is bad even without shadows".

Marked: the grass slope at the cliff edge left of Tomba, where the shadow shows line artifacts. Three parts: the
lines, the cost of shadows on the Ally, and the Ally's frame rate with shadows off.

## Lines — fixed

The lines on the marked slope were the terrain shading itself under the 4° sun (0101). With the sun at 60°
(cb7cb8ad) and the world-fixed map (psxport 8fe120d1, 0092), the report state's slope has no shadow at all
(`scratch/i0091/head/slope.png`). Consecutive presents with a still camera change only where the windmill's
rotor shadow sweeps the hut roof, once per logic tick.

## Cost — measured, open

Town from `scratch/i0092/stops/s2.state`, `ires=0 fps60=1`, 3840x2160 sink, unpaced, two runs each way
(`PSXPORT_DEBUG=perf`):

| | cpu frame p50 | cpu replay p50 | gpu passes | gpu ktri/present |
|---|---|---|---|---|
| shadows off | 319 Minsn | 57 | 4 | 4.8 |
| shadows on | 415 Minsn | 147 | 5 | 6.4 |

The rise is in `ReplayFrame::castShadows`: the guest draw section runs from the sun twice more per logic tick
(at t=1 and at the in-between), about 45 Minsn each. Its profile is the guest's own draw work (GTE math, memory
access) and the write rollback's journal of every store. The journal had zero-filled its byte log before copying
into it on every store; psxport `WriteRollback::note` now appends instead (419 → 415).

The remaining cost is the field draw itself (`Render::frame`, 0x8003F9A8). Timed step by step from the sun in the
town: `Render_overlayTypeDispatch` (0x8003D0BC, the ground) 52%, `Render_objListWalk2` 19%, `Render_objListWalk1`
12%, `Tomba_draw` 7%, `Render_renderWalk` 7%, the HUD steps 1%. Every costly step draws casters, so skipping
steps saves nothing. A cut has to make the ground draw itself cheaper from the sun, or reuse it across ticks when
the sun's camera has not moved; either needs the ground draw's inputs read in the decomp first. The Ally's frame
rate with shadows off is not measured yet.

## Frame rate on the Ally (2026-12-03)

The same state on the Ally's installed build, hidden window paced at 60 fps, 1920x1080 sink, `ires=0 fps60=1`,
25 s, two runs each way. Present interval p99, and CPU per logic frame on the Ally:

| | start | psxport 5a89c7bc | psxport bd0e3608 |
|---|---|---|---|
| shadows off | 24.75–28.5 ms, 323 Minsn | 19.5–20 ms, 298 | 17.25 ms, 273 |
| shadows on | 47.5–49.5 ms, 419 Minsn | 25.5–25.75 ms, 394 | 17.75–24 ms, 361 |

The outline text (`OutlineText::Builder::drew`) settled all of VRAM on every present that showed text, which
made the software GPU draw every pending command each frame; it now settles only its font page. The record
then reads each palette from the deferred log (`DeferPeek`), which scanned every pending command per read.
Each pending entry now carries its own upload offset and mask state and is indexed by the VRAM rows it
writes (beetle-psx fork a523f078), so a one-row read visits only that row's entries. Checked by running the
committed scan beside the indexed one on every read: 0 differences in 270k reads (Tomba 2 town, shadows on
and off) and 183 reads (Spyro 1 Artisans walk).

Shadows still cost about 90 Minsn per logic frame: the field draw run twice more from the sun.

## Status

Resolved (2026-12-05): the lines are fixed (cb7cb8ad, psxport 8fe120d1); the shadow cost moved to plan 0073 and the frame cost is issue 0105.

## Transcripts (2026-12-05)

Resolved. The lines: cb7cb8ad (sun at 60°) and psxport 8fe120d1 (world-fixed map), both on main, and the transcripts
hold no later report of lines from the user. The shadow cost: plan 0073 (3e8d6eb7, on main, `SunShadows` and
`ShadowCasters` at HEAD) replaced the light draw with GPU-resident meshes, shadows on costing +1.4% over off in the
town. The overall frame rate the user reported ("overall perf is bad even without shadows") is issue 0105, where the
user's later words ("Tomba! 2 has terrible performance still", 2026-12-03) are recorded.

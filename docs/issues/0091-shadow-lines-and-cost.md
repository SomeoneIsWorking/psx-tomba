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
25 s, two runs each way. The present interval p99 before → after psxport 5a89c7bc:

| | before | after |
|---|---|---|
| shadows off | 24.75–28.5 ms | 19.5–20 ms |
| shadows on | 47.5–49.5 ms | 25.5–25.75 ms |

Shadows off fell from 319 to 294 Minsn per logic frame here, and to 298 on the Ally. The outline text
(`OutlineText::Builder::drew`) settled all of VRAM on every present that showed text, which made the
software GPU draw every pending command each frame. It now settles only its font page. Each palette read
the record takes from the deferred log (`DeferPeek`, beetle-psx fork 1136f17d) then rejects pending
commands by their VRAM rows before the rectangle test. That scan is still linear in the log, about 10% of
the frame; an index by row would cut it further.

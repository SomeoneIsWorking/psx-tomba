---
id: 0127
title: Chunks of water disappearing near the eye in the open sea
status: resolved
created: 2026-12-08
---

# 0127 — Chunks of water disappearing near the eye in the open sea

User report on Fedora, 2026-12-07, build `46ca949b-dirty+psxport-ba697d09`, the user's settings (better water, sea
and sky, sea swim, perspective, steady vertices on): chunks of water disappear (present 8302;
`~/.config/tomba2/bug-reports/20261207-200922-chunks-of-water-disappearing/`).

Marked: x 51–86%, y 84–100% of `screen.png`. Tomba swims in the open sea; near the camera at the bottom right a dark
green patch of ground shows where water should be.

## Cause

The sea, not better water (the same with it off). Swimming puts the eye at the shore water: the surface records
there cross the ground emitter's near gate (GTE FLAG) and are dropped with their seabed, and the seabed records of
farther cells show through the gap. `ShoreWater` leaves the gap to `OpenSea`, which drew its continued caustics in
the backdrop bucket, under those opaque seabed records, so the gap stayed bare seabed (the cause 0087 found).

## Fix

`OpenSea` sorts each continued caustic tile into the ground bucket the AVSZ4 of its corners picks, as the records'
own surface quads are sorted, so they draw over the records' seabed; the seabed, the fade and the flat sea stay in the
backdrop.

## Evidence

From the report's state, unpaced at ires 0 and 3840x2160, frame 30 (the first frames show the state's own picture):
`scratch/water/x2_30.png`, the marked corner before (left) and with the fix (right). Byte-identical over two runs.

Cost, `PSXPORT_DEBUG=perf`, two runs a side, 40 logic frames: CPU all threads p50 77.6 Minsn a frame on both
(total +0.8%); per present p50 draws 149 to 185 and target syncs 72 to 93, the caustic tiles now drawn between
ground records instead of in one run. Better water itself is unchanged.

## Status

Resolved.

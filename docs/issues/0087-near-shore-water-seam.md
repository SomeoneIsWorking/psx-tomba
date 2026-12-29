---
id: 0087
title: Seam where the near shore water meets the continued sea
status: resolved
created: 2026-12-02
---

# 0087 — Seam where the near shore water meets the continued sea

Found 2026-12-02 (Fedora) while proving plan 0068: swimming in sector 52 near x 0, z 3600, with the sea setting on.

Observed: the bottom of the screen, nearest the eye, shows the shore records' dark seabed under OpenSea's caustics,
darker than the records' own water above a straight screen-wide edge (`scratch/p68/on/s12.png`). Expected: one
continuous water surface.

Cause so far: the guest's GT3/GT4 ground emitter drops a whole record when a corner crosses its near gate, so the big
surface quads (470-700 units a side) under a swimming eye are not drawn, while their seabed, 768 units deeper, is.
`ShoreWater` now counts only drawn records, so OpenSea lays its caustics there, but over the records' seabed and at a
different strength from the records' own vertex colours.

Fix direction: the dropped surface record drawn near-clipped by the host emitter (as its sliver path does for the
console's whole pixels), so the record's own water reaches the eye.

## Status

Fixed. 2026-12-25: OpenSea's caustics (0127) did not cover the gap: its lattice corners fall on drawn neighbours, so it laid next to nothing
there. A shore surface record the ground emitter drops though it faces the eye is now cut in view space and drawn by `ClippedWater::drawDropped`,
with better water's shade when that is on. Seen swimming from the village past x 0 to z 0xC0, better water on and off: the wide dark patch is gone.

What was left near x 0, z 1500 to 1650, a dark cell at the bottom of the screen: OpenSea's tile there sorted behind a large seabed record, whose
mean depth can be nearer than the tile's, and the opaque seabed covered it. `ShoreWater` now also keeps the seabed records drawn, and a sea tile sorts
just in front of every one it lies over on screen. Seen 2026-12-29 (Ally, better water on) in the water at x 0, z 1500, 1575 and 1650 and at x 400,
z 1200: one surface, no dark cell.

## Transcripts (2026-12-05)

Agent-found, never reported by the user; no session after 2026-12-02 worked it.

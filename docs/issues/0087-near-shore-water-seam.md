---
id: 0087
title: Seam where the near shore water meets the continued sea
status: open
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

Open: OpenSea's caustics now sort over the records' seabed (0127), which covers this gap; not re-checked at
sector 52, and the dropped near surface record is still not drawn near-clipped.

## Transcripts (2026-12-05)

Agent-found, never reported by the user; no session after 2026-12-02 worked it.

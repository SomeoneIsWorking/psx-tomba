---
id: 0070
title: Vector HP display
status: done
created: 2026-12-02
---

# 0070 — Vector HP display

User, 2026-12-02 (Fedora), with issue 0086: "And also want a SVG HP display". The vitality (HP) circle and its
counter are drawn as vector shapes, crisp at any internal resolution, in place of the bitmap HUD sprites; same layout,
colours and states (segments filled and emptied, the counter digit) as the game's own.

## Built (2026-12-02)

Setting "Vector HP display" (`PSXPORT_TOMBA2_VECTOR_HUD`, saved, off by default). `VitalityGauge::finish` replaces
the gauge's ring, disc and segment quads with NOPs and draws, before each one's node, the same piece as host
polygons placed at sub-pixel positions: the ring and disc halves in the art's colour bands under B/2 + F/2, each
full segment's 45-degree sector with the art's red-to-pink radial gradient, an empty one in (0, 0, 8), with the
art's dividers as straight bars of even width (issue 0099). The centre comes from the ring's left half, so the gauge's other callers and its widescreen anchoring
place it too. The digit is lettered in Fredoka Medium (500; Sniglet ExtraBold until issue 0100) through four outline fonts, one per colour family of the
digits' CLUT (`text_fonts::kDigits*`), which raised psxport's outline font limit to 8. Shown on
`scratch/repro/s61sea/shore_town.state` at 16:9 with ires auto (8x) and the 4K sink:
`scratch/repro/hp86/gauge_off_on.png` right. Quads in CLUTs other than full and empty draw as bitmaps.

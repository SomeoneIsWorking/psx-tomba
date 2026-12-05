---
id: 0102
title: Tomba stands on a slope instead of sliding off
status: resolved
created: 2026-12-03
---

# 0102 — Tomba stands on a slope instead of sliding off

User, 2026-12-03, device not stated (photo of the screen): "I think tomba is supposed to slide off slopes".

Photo: the village island, Tomba standing on the steep stone cliff face below the grass rim, facing it, the blackjack
icon at the bottom. Kept as `scratch/i0102/report.jpg` (game picture, not committed).

Status: fixed (2026-12-03). Owners: `game/world/sea_sector.cpp` (`planCells`), `game/player/slope_slide.cpp` (`SlopeSlide`).

## Finding (2026-12-03)
The spot is the cliff below the grass ledge by the beach fence, x 2432..2751 at z 3968: ground we added in 0095
(`SeaSector`), which makes every cell of the drawn ground over the sea a floor of the beach's kind (0x301). The cliff
falls about 560 units over 320, about 60 degrees. Retail area 0 has no floor steeper than 45 degrees (|dy| <= 63 per
64-unit cell over all 50 sectors) and no slide: its ledges end and Tomba falls.

Retail's slide (tomba2-decomp `collision-sectors.md`, `Tomba_surfaceMode` 0x800532A0): a type 0, surface 3 floor
(0x3001) puts Tomba in mode 0x33 once his pitch reaches 0xF0 (about 21 degrees). Mode 0x33's handler in
`0x80058918` exists only in area 5 (`0x8010F948`, A05.BIN) and area 18; in area 0 the mode does nothing. Giving the
cliff cells 0x3001 froze Tomba on it in mode 0x33 (tried and reverted).

Two ways to make it right:
- Drop: cells too steep to stand on carry no floor, as at every retail ledge. Tomba walks off the ledge and falls
  into the sea; falling from the ledge edge he passes through the sloped rock below it.
- Slide: run area 5's slide routine (`0x8010F948`, 374 instructions) natively in area 0 for mode 0x33, and give
  the steep cells the slide floor. Tomba slides down the face into the sea with retail's slide animation.

User, 2026-12-03, choosing between the two: "Slide". Area 5's slide routine runs in area 0 for mode 0x33, and the
steep cells of the sea run get the slide floor.

## Fix
`SeaSector::planCells` gives a cell of the sea run whose pitch (as `Tomba_floorTangent` derives it from the cell's
tangent) reaches 0xF0 retail's slide floor, 0x3001; flatter ground keeps the beach's kind. `SlopeSlide` overrides the
mode dispatch `0x80058918`: mode 0x33 in an area other than 5 and 18 runs area 5's slide `0x8010F948`, ported, and
everything else runs the original. Area 5's routine calls only MAIN.

Shown from report 142045's state, `door 1 0`, `spot 0 0 1 2900 -704 3968`, Left held 30 frames: Tomba walks the
ledge, slides down the cliff face seated, feet first, and splashes into the sea (`scratch/i0102/walk_sheet.png`,
`walk_zoom.png`). Placed on the face (`spot 0 0 1 2600 -460 3968`) he slides to its foot at x 2371 within 30 frames;
before, he stood at (2600, -577).

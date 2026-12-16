# 0017: at a room's end the model stops where the 4:3 camera stops

Status: parked (2026-12-16): costly for its gain. Owner: none (the room models, `0x8002DA2C`'s lists).

## Observed
At the first field (warp 0/0, camera at the room's left end) the foliage canopy ends 69 columns and the ground 23
columns left of the picture, so 21:9 shows sky past them and 16:9 shows the ground's end. Listing every block
(`AreaModelBlocks`, issue 0016) changes nothing there: the model holds no geometry past its end, because the 4:3
camera never shows it.

## What a fix takes
Tombi-Decomp's port builds an extra block per room end by extruding the model's outward edges with their own
texture tiling (`port2/runtime/ws_edge.c`, per-room enable list, plus `ws_trick.c`, `ws_pigs.c` for other rooms).
That is per-room geometry synthesis and review; parked under the 2026-12-16 rule (no large work for a small gain).
A cheaper alternative, black past the model's end as `PaintedRoomProjection` does for painted rooms, needs the
model's x extent projected per frame.

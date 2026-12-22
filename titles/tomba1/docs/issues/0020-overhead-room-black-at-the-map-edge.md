# 0020: An overhead room is black beside its map at the camera's limit

Status: open (2026-12-22). Owners: `tomba1::OverheadRoom` (`titles/tomba1/game/render/overhead_room.h`),
`PaintedRoomProjection`.

## Reported
`20261216-183152` (build 50b8ee28): in the Dwarf Village seen from above, at the left end of the camera's travel, the
widened picture has a black bar on the left. The view could sit further right, where the map goes on.

## Cause
The guest stops its camera with the 4:3 view's edge on the map's edge, so the margin past it holds no map. The map is one
8-bit picture kept whole in RAM, of which the guest copies a 384 x 256 window into VRAM each frame; a 16:9 canvas is
428 columns, so a view moved right would run out of that window too.

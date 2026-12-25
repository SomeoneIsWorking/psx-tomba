# 0020: An overhead room is black beside its map at the camera's limit

Status: fixed (2026-12-22). Owners: `tomba1::OverheadRoom` (`titles/tomba1/game/render/overhead_room.h`),
`PaintedRoomProjection`.

## Reported
`20261216-183152` (build 50b8ee28): in the Dwarf Village seen from above, at the left end of the camera's travel, the
widened picture has a black bar on the left. The view could sit further right, where the map goes on.

## Cause
The guest stops its camera with the 4:3 view's edge on the map's edge, so the margin past it holds no map. The map is one
8-bit picture kept whole in RAM, of which the guest copies a 384 x 256 window into VRAM each frame; a 16:9 canvas is
428 columns, so a view moved right would run out of that window too.

## Fix
`OverheadRoom` draws the map's columns beside the guest's window from RAM, and the people on them; the view stops at the
picture's edges, giving a short side's columns to the other. The right edge is where the camera's right limit puts the
4:3 view's edge (`SectionCamera`), since the map's data ends in black columns past it.

## Shown
Area 2/0 with the camera held at each limit, 1920 wide: the left limit is filled to both edges; the right limit to
column 1915, the one black map column the 4:3 view shows there too. Area 5's rooms were not run.

Lost again from 4e196832 to 2026-12-26: 0024.

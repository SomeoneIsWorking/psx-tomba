# 0016: at 21:9 the room model ends inside the canvas in mid-room

Status: resolved (2026-12-16). Fix: `AreaModelBlocks` (`game/render/area_model_blocks.cpp`). Owner: the area model
link `0x8002DA2C` (`SCUS_942.36`).

## Reported
User, 2026-12-16: at 21:9 the foliage and scenery end before the screen edge (after `ObjectCull`, issue 0012).

## Cause
The room is one WMD model cut into 80-unit blocks (count at +0, offsets from +4; pointer `0x1F800330`). Each frame
`0x8002DA2C` clears the draw list `0x800B00F8` (count at +3, room for 0x58 pointers) and calls the area overlay's
hook from `0x8007C640[area]`, which lists a camera-x window of blocks sized for the 320-column picture: area 0
section 0 lists `lo = (camera + 0x64) / 80` to `lo + 8` (Tombi-Decomp `a00LinkAreaModelBlocks`; area 1 and 3 in
`selectArea1VisibleModels`, `animateArea3Palettes`, some sections in several strips). `drawAreaModelList`
`0x8004DB3C` draws only the listed blocks, so `MeshChunk`'s canvas cull never saw the rest: in 1/1 and 1/2 the right
margin showed sky past the balloon tree's ground, in 3/1 and 6/0 the left margin lacked the castle and the hill.

## Fix
`AreaModelBlocks` runs the original link and then grows every listed run of blocks on each side by
`ceil(longest run * that side's drawn margin / 320)` blocks, the guest's own blocks-per-column density, within the
model and the list's room. Polygons outside the canvas are dropped by the mesh cull as before. With no margins it
returns before reading the list, so 4:3 is untouched.

## Shown
`scratch/t1cull/blocks_before_after_21x9.png` (warps 1/1, 1/2, 3/1, 6/0 at 5040x2160, before left): the margins hold
the room's ground, tree, castle and hill. 16:9 (3840x2160) shows the same rooms whole.

## Left
At a room's end the model itself stops (area 0's first field: the canopy 69 columns, the ground 23 columns left of
the picture); issue 0017.

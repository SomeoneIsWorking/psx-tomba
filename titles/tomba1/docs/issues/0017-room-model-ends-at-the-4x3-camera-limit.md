# 0017: at a room's end the model stops where the 4:3 camera stops

Status: open (2026-12-16); resolved for the first field's left end. Fix: `AreaModelEnds`
(`game/render/area_model_ends.cpp`). Owner: the area model link `0x8002DA2C` and its list `0x800B00F8`.

## Observed
At the first field (warp 0/0, camera at the room's left end) the foliage canopy ends 69 columns and the ground 23
columns left of the picture, so 21:9 shows sky past them and 16:9 shows the ground's end. Listing every block
(`AreaModelBlocks`, issue 0016) changes nothing there: the model holds no geometry past its end, because the 4:3
camera never shows it.

## Fix
The approach and its rules are Tombi-Decomp's (afsenovilla, MIT, `port2/runtime/ws_edge.c`). Once per room model and
end, one extra block in the model's own format is built and held in the title data window (`Core::mapTitleData`,
`0x9F000000`). It carries the model on past its end: every free edge of the end's silhouette that faces outwards,
of a polygon that does not face sideways and is a surface that goes on (ground starting a chain of three polygons,
or a tile whose texture another polygon reuses), is extruded along x in pieces of at most 40 units, keeping its
height, depth, colours and texture rows; along x the texture goes on at the polygon's own texel density and wraps
inside the tile that material uses in the room. Cards and risers count only at or past the end's ground line, so
a house or tree inside the 4:3 picture keeps its outline. The reach is 3 units per margin column plus 96. While one
of the end's four outermost blocks is listed, those four and the extra block are listed, so `drawAreaModelList`
`0x8004DB3C` and the mesh cull draw it as any other block. Nothing is mirrored or stretched.

Enabled for area 0 section 0's left end only (17 edges, 241 quads at 21:9). Tombi-Decomp's invented ground
undulation and its hand-placed prop copies (the apple tree, the fence) are not taken: the room's own flat ground,
tree line and hills carry on. With no margins nothing runs.

## Shown
Hidden runs, ires 0, fps60 on, `warp 0/0`: 21:9 at 5040x2160 and 16:9 at 3840x2160 fill the left margin with the
canopy, the hill band and the ground (`scratch/t1ends/first_field_ends.png`: 21:9 before, 21:9 after, 16:9 after).
Against the binary before the change, the 21:9 picture differs only in columns 0..949 of the 1080-column left
margin; the 4:3 centre and the right margin are identical. Two 21:9 runs match each other, and two 4:3 runs match
each other, list only the link's nine blocks and build no end block.

## Left
Status for the other ends: not surveyed (stopped 2026-12-16). Only area 0 section 0's left end is turned on.

To look at an end, `camera-limit left|right|off` (`DevCameraLimit`) holds the camera at the section's limit from
`SECTION_CAMERA_BOUNDS` `0x8007B680` (minX, maxX, minY, maxY per section), through the follow's own clamp. It holds
in rooms where the camera follows Tomba (1/1, 1/2). It does not hold during area 0 section 0's opening scene,
where the event camera runs.

Seen so far with every end turned on for a look, at 21:9 with the camera held at a limit. None of these is
judged or turned on:
- 0/0 right end: 34 edges, 561 quads.
- 1/1 left end: 2 edges, 37 quads. The straw hut reaches the picture's edge, so little is missing.
- 1/1 right end: 17 edges, 212 quads. The straw wall and fence carry on. Tombi-Decomp instead stands the room's
  rock with the cave door again past the end. That copy is a placement the room's data does not hold.
- 1/2 left end: 6 edges, 76 quads. A strip of clear colour still shows at the far left.

Survey notes:
- Warps to 0/1 and 0/2 arrive in 0/0, and 9/6 arrives in 9/0 (the game's own arrival).
- Some warps to x/0 land in an arrival scene, and the next warp is refused until it ends.
- The warp to 17/0 faults (`guest task 0 exited with fault at 0x01E00080`, ambiguous code-image identity).
- Areas 2, 5 and 8 are painted or overhead rooms with no block list, so `AreaModelEnds` does not apply there.

Scan of 2026-12-26 at 16:9: a strip shows past the model at the left end of 10/3 and 10/7, both ends of 14/2 and 18/1, the rooms 4/4 to 4/19,
and around the tunnel of 9/6. The end block changes nothing in 4/4 to 4/19 and draws a wrong beam at 3/3's left end.
The fault at 17/0 was a section without content (0011).

Next: for each block-list area (0, 1, 3, 6, 7, 9, 10, 13, 14, 18, 19), hold each end with `camera-limit` at 16:9
and 21:9. Compare the end turned off and on, and add the ends that look like part of the room to `kRooms`.

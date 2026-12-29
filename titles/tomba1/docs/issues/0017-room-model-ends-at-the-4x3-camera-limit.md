# 0017: at a room's end the model stops where the 4:3 camera stops

Status: resolved (2026-12-26). Owners: `AreaModelEnds`, `FrontWall`, `RoomView`, `MeshChunk::drawnColumns`, `BackdropRing`
(`titles/tomba1/game/render/`).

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

## The other ends (2026-12-26)
Every section was looked at once at 16:9, the camera held at each limit. The strips had four causes:
- A room cut out of a front wall (4/4 to 4/19, 12/x): the wall stops at the 4:3 edge. `FrontWall` carries it on, a rule of Tombi-Decomp's
  (MIT, `ws_room3d.c`).
- A model that fills the 4:3 edge from top to bottom and then ends (10/3 and 10/7 left, 3/1 right, 14/2 both, 18/1): `RoomView` stops the
  view at that end and gives its columns to the other side. The camera and play do not change. 18/1 is too narrow for that and stands
  between two slim black sides.
- That moved view reached past the even canvas the mesh and sprite culls kept, so 14/2's far side was cut off. They now keep the frame's own
  drawn columns (`MeshChunk::drawnColumns`).
- 9/6: the sky is a ring of eight columns whose hidden ones the canvas shows. `BackdropRing` drew them for area 4 only; areas 1 and 9 have the
  same ring at `0x8012042C` and `0x8011C4CC`.

Seen after the fix: no strip at either limit in those rooms. In 12/12 the curtain of the next room shows at the right limit; it is part of the model.

To look at an end, `camera-limit left|right|off` (`DevCameraLimit`) holds the camera at the section's limit from
`SECTION_CAMERA_BOUNDS` `0x8007B680` (minX, maxX, minY, maxY per section). It does not hold during area 0 section 0's opening scene.
Warps to 0/1 and 0/2 arrive in 0/0, 9/6 in 9/0 and 10/3 in 10/7 (the game's own arrival). Not looked at after the fix: 21:9.

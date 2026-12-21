---
id: 0145
title: A huge black shape covers the view by the waterfall
status: resolved
created: 2026-12-22
---

# 0145 — A huge black shape covers the view by the waterfall

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154525`. Each folder holds the state.

While Tomba hangs on the red-tiled roof, a large black surface with stray coloured bands fills the right half of the
picture.

## Cause

The shape was the rope ladder on the big tree (`LadderModel`, "3D objects"). Its top piece's UVs narrow from 192-254 to
216-233, so they do not fill the art's box, and `game/render/ground_card.cpp:GroundCard::GroundCard` filed each corner
by whether its U was the box's left edge: two corners fell in one slot and the box's top left stayed at the world's
origin, from where the piece's bars ran to the ladder.

## Fix

`GroundCard` maps texels to the world by the quad's own two triangles, as the GPU maps the packet's texels, so any UV
quad places right; a rectangle's map is unchanged where its corners are a parallelogram, as the ladders' and fences' are.

Checked 2026-12-22 from the report's state: the shape is gone on real presents and in-betweens (it was in every one
before), and the hut, tree and waterfall behind it show.

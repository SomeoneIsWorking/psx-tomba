---
id: 0061
title: Real sea and sky with clouds (optional mod)
status: in-progress
created: 2026-11-12
---

# 0061 — Real sea and sky with clouds (optional mod)

User, 2026-11-12: replace the sea/sky background atlas with a real sea and a real sky with clouds, as an
option. Extends G006 (Better water) to the backdrop.

## What is drawn now

Field backdrops are 2D tile grids (`TileGridLayer`, `game/render/tile_grid_layer.cpp`,
`native-render-2d-tilegrid.md`): 16x16 tiles from a VRAM atlas walked over a map, scrolled by the camera,
with CLUT palette cycles for the water shimmer (`palette_cycles.*`). Gradient skies are G4 bands
(`GradientBackdrop`, A0E).

## Steps

1. **RE the backdrop.** For each area with a sea/sky backdrop, name the grid emitter, its map and atlas
   (tpage, CLUT, cell range), its OT bucket, scroll inputs and parallax factor, and the palette cycle that
   animates the water. Record in the decomp (`external/tomba2-decomp`: symbol map and `docs/notes/field-tile-grid.md`); which areas carry
   it goes in this plan.
2. **Identify the sea/sky cells.** Classify map cells as sky, sea or other (shore, islands) from the map
   data, never from pixels. The horizon line comes from the map rows where sky cells end.
3. **Host render.** Under the setting, the grid emitter skips sky and sea cells and the host draws, in the
   same OT bucket: a sky (gradient plus procedural clouds drifting with the guest's scroll and parallax)
   and a sea surface (procedural waves to the horizon, phase from the guest's palette-cycle counter so it
   moves when the original moves). Both read the blended camera, so in-betweens are smooth, and cover the
   widescreen draw window.
4. **Setting.** A saved setting in the config owner, default off, off under oracle comparison. Guest state
   is never written; the off path is the current emitter unchanged.

## Proof

Each RE'd area at 4:3 and 16:9 with the setting on: horizon and shore match the original's, clouds and
waves move with the scroll at 60 fps (crops across consecutive presents), nothing else in the bucket
changes. Setting off: byte-identical to the current build.

## Constraints

No new art assets on disc or in git: clouds and waves are procedural shaders. No change to collision,
camera or any guest state.

## User direction (2026-11-13)

"For sea, you can find the existing water and expand it to cover everywhere." The sea is the game's own
existing water: find its drawer, mesh or strips and texture by RE, and extend that drawing to cover the whole
backdrop, instead of a host-drawn procedural sea. This replaces step 3's sea surface; the sky part of step 3
stands.

Design (coordinator, 2026-11-13; `docs/project-goals.md` G006): sea and sky and the later better-water mod share
one water owner. This mod decides where water is (the game's own water drawer's coverage extended over the
backdrop); better water (G006, its own setting) decides how it is drawn. Build the sea as that owner, so a
different draw of the same surfaces can slot in later.

## User direction (2026-11-18)

"I was thinking 3D clouds instead." The sky's clouds are 3D: volumetric clouds the host renders in a shader
(ray-marched density, lit by the sky's sun direction), placed in world space so they show depth and parallax
as the blended camera moves, instead of a flat procedural cloud layer. This replaces the "procedural clouds"
of step 3; the gradient sky, the bucket, the draw window and the no-asset constraint stand.

## Step 1 result (2026-11-18)

The sea-and-sky backdrop is A00's grid (the opening seaside and the beach town), RE'd in
`external/tomba2-decomp/docs/notes/field-tile-grid.md` ("What each area's grid shows"). Classification from the map
and the area's palette cycle, never pixels: sky is palette 0 (rows 0-32, the cloud band in rows 30-32), the horizon
is row 33 (palette 1), sea is every tile whose palette A00's cycle FUN_80115B88 animates (palettes 3-5, rows 36-71);
rows 34-35 (palette 2) are the far shore. The other grid areas (A06, A07 and the boss arenas A0A/A0B/A0D/A0F) show
no sea or sky; A0E's sky is `GradientBackdrop`, a later candidate for the clouds alone.


## Started (2026-12-01)

User, 2026-12-01 (Fedora): "I want to start Tomba! 2 model and texture editor work I mentioned some time ago, along
with sea&sky mod". Next: step 3 on A00, the sea as the game's own water extended over the backdrop and 3D clouds
over the gradient sky.

User, 2026-12-01 (Fedora): "sea&sky first unless it depends on model editor (it might due to 3D clouds idk)". It does
not: the clouds are ray-marched in a host shader from procedural density (the no-asset constraint above), and the sea
extends the game's own water drawing, so neither needs authored models or textures. Sea and sky go before psxport
plan 0204.

User, 2026-12-01 (Fedora): "The game starts with a fisherman pulling you out of the sea..." The game's own sea is in
the opening, where the fisherman pulls Tomba out of it: that sea's drawer and texture are the water to extend.

User, 2026-12-01 (Fedora): "please learn about these or make docs, I don't want you to have to re-learn the game
everytime". The sea's RE is `external/tomba2-decomp/docs/notes/a00-sea-and-water.md`; how to reach the opening and
read its draws is `docs/reaching-screens.md`.

## Step 3 design (2026-12-01)

The opening's shore sea is the game's water: a seabed at world Y 640 under a caustic water surface at Y -128 (B+F),
both ground records animated by A00's palette cycle. Under the setting, the backdrop grid's sea tiles (palettes 3-5)
and sky tiles (palette 0) are skipped and the sea owner draws, from the grid emitter so the replay's blended camera
moves it, a seabed plane and a water-surface plane to the horizon with those textures, CLUTs and blend, clipped and
projected in float with vertex places, tiled one texture tile a quad near the camera and faded to the far sea colour
before tiles shrink to a few pixels. The sky is a record op drawn in the backdrop bucket: a host shader that
ray-marches the clouds at native resolution into a side target, composited with dither (psxport).

## Step 3, sea and gradient sky built (2026-12-01)

`OpenSea` (`game/render/open_sea.cpp`) draws under the setting from A00's grid emitter, which then leads no tiles:
the map is all sea and sky (rows 0-6 sky with clouds, 7-71 sea). The sea is a flat plane at the shore water's level in
the painted sea's colour (24,168,232), hazing to its horizon colour (140,206,230) on 48-segment rings out to 320 tiles,
with the shore water's caustics added lightly (0x10-0x40) one tile per 576 units near the eye, faded out between 8 and
15 tiles; the sky shades from the horizon colour to the painted sky's (33,58,160) over 0.09 rad of elevation, as the
panorama does over 30 rows. A first version laid the shore's seabed and caustics at full strength: the shore records'
own B+F water then added onto an already bright sea and burned a white band along the shore (walking left from the
start entry, 2026-12-01); under the shore water the sea must be as dark as the panorama it was drawn for. The horizon
is the camera's level line, 26 guest rows above the painted one at the windmill; from the start entry the two nearly
agree. Still to do: the clouds (the psxport HostShade op), then the 60 fps crops and the
4:3/16:9 on/off proof.
From the town's heights (the windmill, 5400 units above the water) every visible patch of sea lies past the texture
detail, so it is the flat gradient where the painted panorama showed caustic tiles; the texture cannot reach that far
without aliasing at 8x. The waves there want a per-pixel procedural sea through the same host-shader op as the
clouds.

User, 2026-12-01 (Fedora): "Can you go left from the start and see how it looks against the game's own water
there?" Check the open sea where it meets the shore records' water, walking left from the field's start entry.
Walking left from the start entry (2026-12-01), the open sea now meets the shore water without a seam, but it is
plainer than the painting: no sun-glint path, no sparkle past the caustics, no clouds. The glint and waves join the
clouds in the host-shader step.

User, 2026-12-01 (Fedora): "Why don't you expand the water there? Why don't you expand the existing water at the
beginning?" The sea is the shore's own water continued outward from where its records end, at their strength and in
their layers, not a flat plane under them: the extension covers only the sea the records leave, so nothing stacks
under their B+F surface.

Built (2026-12-01): `ShoreWater` (`game/render/shore_water.cpp`) notes the surface records (CLUT 0x3AFF, tpage 0x002F)
of each ground slot entityLoop lists and answers their strength at a sea point. Near the eye `OpenSea` lays the seabed
(Y 640, modulation 0x40) and the caustic surface (Y -128, B+F) one texture tile a lattice cell, the caustics at
0x80 times what the records leave (1 - their strength), so they continue the records' own fade instead of stacking on
it. Between 8 and 15 tiles the seabed's modulation falls while a B+F flat layer adds the flat sea's colour, and the
flat sea starts at the continued water's mean colour (135,255,255), deepening to the painted sea's by 60 tiles and
hazing to the horizon colour. Walking left from the start entry, the shore records run into the continued water
without a band or step.

User, 2026-12-02 (Fedora): "Can you make sun and clouds and real shadows?" The sky gets a sun as well as the 3D
clouds: a sun disc and its glow in the sky at one world direction, the direction the clouds are lit from and the sea's
glint path points to. The real shadows are plan 0069, cast from this sun.

## Sun and 3D clouds built (2026-12-02)

`OpenSea::sky` draws one screen quad under a psxport `SkyShade` (psxport `docs/presentation.md`, Sky shade) in place
of the gradient bands: the same horizon-to-zenith gradient, a sun disc and glow at world direction
(-0.692, -0.07, 0.702) (Y down), low over the sea ahead of the start entry's camera, and a cloud layer 4000 to 7000
units above the sea, noise cells 2600 units across, cover 0.45, ray-marched per pixel and lit toward the sun, drifting
with the display field clock and hazing into the horizon. The quad covers the whole screen under the sea, so no row
between the far sea's edge and the horizon is left uncovered (a first version stopped two rows below the horizon and
left a black line at the far left at 16:9). Checked from the start entry and the windmill at 4:3 and 16:9, and over
consecutive 60 fps presents walking: the sun moves with the camera as the guest's cliff edge does. Still to do: the
sea's sun-glint path and waves (a per-pixel sea shade), and the sky's GPU cost on the Ally.


## User direction (2026-12-03)

User, 2026-12-03 (device not named): "Btw in sea&sky when I said "3D clouds" I was more thinking of clouds like this
to replace the atlas ones but you added like an entire layer of dark clouds in the sky instead". The reference picture
is a single soft white cartoon cumulus: a cluster of overlapping smooth spheres, a big one in front, smaller ones
trailing to each side, a flat-ish underside, matte grey-white shading from one light, no texture.

So the clouds are not a ray-marched cover layer: each of the game's own atlas cloud sprites in the sky band is
replaced by a 3D puffy cloud of that look, standing where the sprite stood and drawn as solid shaded geometry lit from
the sky's sun. The ray-marched layer built on 2026-12-02 is removed. The gradient sky, the sun and the no-asset
constraint stand (the cloud shape is built from spheres, not an authored model).

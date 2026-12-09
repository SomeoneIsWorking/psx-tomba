---
id: 0061
title: Real sea and sky with clouds (optional mod)
status: done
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

User, 2026-12-01 (Fedora): start the Tomba! 2 model and texture editor work raised earlier, along with the
sea and sky mod. Next: step 3 on A00, the sea as the game's own water extended over the backdrop and 3D clouds
over the gradient sky.

User, 2026-12-01 (Fedora): sea and sky first, unless it depends on the model editor (perhaps for 3D clouds). It does
not: the clouds are ray-marched in a host shader from procedural density (the no-asset constraint above), and the sea
extends the game's own water drawing, so neither needs authored models or textures. Sea and sky go before psxport
plan 0204.

User, 2026-12-01 (Fedora): the game opens with a fisherman pulling Tomba out of the sea The game's own sea is in
the opening, where the fisherman pulls Tomba out of it: that sea's drawer and texture are the water to extend.

User, 2026-12-01 (Fedora): record what is learned in docs so the game need not be re-learned
each time. The sea's RE is `external/tomba2-decomp/docs/notes/a00-sea-and-water.md`; how to reach the opening and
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

User, 2026-12-01 (Fedora): go left from the start and compare it with the game's own water
there Check the open sea where it meets the shore records' water, walking left from the field's start entry.
Walking left from the start entry (2026-12-01), the open sea now meets the shore water without a seam, but it is
plainer than the painting: no sun-glint path, no sparkle past the caustics, no clouds. The glint and waves join the
clouds in the host-shader step.

User, 2026-12-01 (Fedora): extend the existing water there, the water at the
beginning The sea is the shore's own water continued outward from where its records end, at their strength and in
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

User, 2026-12-02 (Fedora): a sun, clouds and real shadows are wanted The sky gets a sun as well as the 3D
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

User, 2026-12-03 (device not named): the 3D clouds meant were clouds like this reference, replacing
the atlas ones, not a whole new layer of dark clouds across the sky. The reference picture
is a single soft white cartoon cumulus: a cluster of overlapping smooth spheres, a big one in front, smaller ones
trailing to each side, a flat-ish underside, matte grey-white shading from one light, no texture.

So the clouds are not a ray-marched cover layer: each of the game's own atlas cloud sprites in the sky band is
replaced by a 3D puffy cloud of that look, standing where the sprite stood and drawn as solid shaded geometry lit from
the sky's sun. The ray-marched layer built on 2026-12-02 is removed. The gradient sky, the sun and the no-asset
constraint stand (the cloud shape is built from spheres, not an authored model).

## Decision: the clouds' host path (2026-12-08)

Two ways were open for the 3D clouds: extend the per-pixel shade op (the sky's own op, as the surface shade did for
water) or ray-march at native resolution into a side target composited with dither (step 3 design, 2026-12-01).
Consulted Fable (2026-12-08); decided the first. The puffs ride a per-record psxport `SkyScene` (host GP0 words like
`SurfaceScene`, the record's last one holds) into record.frag's Params, and the sky op's `RECORD_SKY` shader meets
each puff along the pixel's ray and composites it over the gradient in the same op. So the clouds are in the sky's own
OT bucket and op, need no extra target or pass, keep the 8x sink's sharp silhouettes (a native-resolution side target
magnified 8x is the blur the user rejected), and come through the replay's redraw with the blended camera for free.
The rejected noise cover layer is removed with its four `SkyShade` words and its time word.

## Step 3, clouds on A00 (2026-12-08)

Each of the backdrop grid's cloud sprites is a puff (`SkyClouds`, `game/render/sky_clouds.cpp`). RE correction: A00's
grid has two cloud bands, not one (tomba2-decomp `field-tile-grid.md`): rows 30-32 (palette 0) are thin high clouds at
the top of the view, rows 34-35 (palette 2, not a far shore) the puffy cumulus just above the painted horizon (row
36). A sky row's clouds are its cells that differ from the row's commonest tile; each connected run of them (seven
per map repeat, four repeats a turn: 28 puffs) is one puff: its centre column and lowest edge give its direction (the
scroll step's own mapping of camera yaw and pitch to the panorama, 2304 and 2280 px a turn), the elevation measured
up from the painted horizon row so it sits over the sea as the sprite did; its width in columns its half-width, its
rows over columns its height; its first cell its seed, so a puff keeps its shape. Puffs stand 60000 units out from
the middle of the ground map (`g_GroundMap` 34 x 20 cells of 640), so walking the field shows parallax, and drift
round that middle by the frame tick through a `ReplayClock` (one map repeat over the tick's wrap, so it carries over
it). The shader's puff is six spheres on a flat underside, white toward the sun and a grey from the sky's own colours
away from it; A00 has no time of day in the RE, so the cloud colours follow the sky's panorama colours.

Proof (2026-12-08, start entry walking left to the cliff, ires 0, fps60, sink 3840x2160; crops in
`scratch/clouds/`): setting off, main and this build each twice, presents 150-152 byte-identical across all four;
setting on, two runs identical. 4:3 and 16:9 crops at the cliff against the setting-off sprites. Presents 76-78
while the camera pans: the tall puff's left edge steps +73 then +65 px (4K), the middle 2.5 to 4 px off halfway; the
guest's own tree canopy edge steps +69 then +66 (1.5 to 2 px off) in the same presents, so the puff follows the
blended camera. Cost against main with the setting on (the noise layer): GPU draws, binds, passes and shaded pixels
unchanged; CPU +0.12 Minsn a logic frame in game-logic and +0.25 in replay (the map read and the 513-word scene
packet, the same at any resolution); on the GPU one bound test per puff per sky pixel.

Next: the sea's sun-glint path and per-pixel waves far out, through the same sky op (below the horizon it shades the
far sea instead of the flat rings), then A0E's `GradientBackdrop` sky.

## Step 3, the far sea's waves and glint (2026-12-08)

The far sea is shaded per pixel in the same sky op: below the horizon the `SkyScene` sea meets the ray with the sea
plane and gives it the flat sea's colour by distance (the continued water's colour deepening to the painted sea's by
60 tiles, hazing into the horizon colour by 320), so `OpenSea` no longer lays the 48-segment rings. A chop of three
waves (900, 520 and 310 units, slopes 0.1 to 0.06, periods 256, 128 and 64 frame ticks so their phase carries over
the tick's wrap, phase from the sky's `ReplayClock`) tilts the surface; each wave fades out where it spans under a few
pixels along the grazing ray, so the horizon stays clean at 8x. The tilt changes the sky's Fresnel reflection about the
flat sea's, so the mean colour stays the one the near water's fade layer adds and the two meet without a seam, and
the sun's glint is drawn where the tilted reflection meets the sun. The sun stands 60 degrees up (plan 0069), so its
glint path falls far below the horizon: it shows only where the view looks steeply down on the far sea; the painted
panorama's low-sun sparkle along the horizon is not drawn.

Proof (2026-12-08, the cliff left of the start entry, ires 0, fps60, sink 3840x2160; crops in `scratch/clouds/`):
setting off, step 1's build and this one each twice, presents 76-78 and 200 byte-identical across all four; setting on,
two runs identical; 4:3 and 16:9 crops, and the far sea at full resolution. With the camera still (presents 200-203),
every present changes the far sea by the same amount (mean 0.48, 0.49, 0.48 in one band; 0.82, 0.82, 0.83 in
another), so the chop moves at 60, not at 30. Cost against step 1 with the setting on: CPU 3.7 Minsn a logic frame
less (the rings' projection and clipping), 192 fewer triangles and 3.7 Mpx fewer shaded pixels a present; on the GPU,
three waves and two gradient lookups per far-sea pixel.

Next: A0E's `GradientBackdrop` sky (below).

## Step 3, A0E's sky (2026-12-08)

A0E keeps its retail sky under the setting. Its sky is FUN_80114178's four G4 bands (`GradientBackdrop`): blue
(0xAC0606) down to lavender (0xEA9898) at the pitch row plus 120, then navy (0x390000) below it, hung from the camera
pitch the replay blends. There is nothing in it the sky op would place from the RE: the area has no backdrop grid and
so no cloud sprites (the clouds stand only where a sprite stood, 2026-12-03), the RE gives it no sun direction, and its
three-colour profile with navy under the horizon is not the op's horizon-to-zenith shade. A0E gets clouds or a sun
only once one is found in its own code or data.

With A0E settled, the step-1 areas are done: A06, A07 and A0A/A0B/A0D/A0F show no sea or sky.

## Review fixes: whole clouds, the painted horizon, no wave aliasing (2026-12-08)

Coordinator review of step 2: puffs cut flat on one line, moiré stripes in the far sea, clouds reading as flat 2D
blobs, and the high band gone with a thin strip of sky.

- **The sky's room.** The painted horizon stands below level: with the camera level the grid's walk puts the top of
  A00's first sea row 24 native pixels under the screen's centre (`TileGridLayer::levelScreenY`: the scroll step's Y
  at pitch 0 is 8H - 32, scroll Y lands at row 120), a dip of atan(24 / H). The real sea's horizon stood at level, so
  the view lost that much sky and the high band (rows 30-32, 8.8 degrees over the painted horizon) left the screen.
  The sky op now curves the sea away from the eye to a sphere whose horizon lies that dip below level
  (`SkyShade::horizonDip`), the sky's gradient rises from it, and each puff's underside stands at its painted
  elevation over the painted horizon seen from the eye. The flat sea hazes out by the curved horizon's distance, and
  deepens to the panorama's sea past the continued water by 0.3 of it, so the far sea is the painting's deep blue up
  to a light line at the horizon.
- **Whole clouds.** The flat line was the old silhouette fallback drawing every ray that passed under a puff's base
  at the rim's opacity. A puff is now a volume: nine spheres, each thinning to its rim, its density rising from zero
  over its base's first 0.12 half-widths, its opacity from the optical depth along the ray, so the rim and the base
  fade over many pixels instead of cutting. The low cumulus (palette 2) is dense, the high band (palette 0) thin.
- **Volume light.** The light at a puff's entry point is the sun's through the puff the same way (soft
  self-shadowing), on blended normals, plus the zenith's on the crown and a greyer horizon light on the base, and a
  glow on thin edges toward the sun. A puff behind the curved sea's horizon is hidden by it.
- **No aliasing.** Eight waves of unrelated lengths and headings round one wind replace the three; each fades to its
  mean where its phase would turn more than about half a radian a target pixel, measured from the sea points of the
  rays one pixel across and down, so the fade follows the footprint at any ires and toward the horizon. The slope
  variance a wave loses widens the glint's lobe at the same energy.

Proof (2026-12-08, the cliff left of the start entry, ires 0, fps60, sink 3840x2160; crops in `scratch/clouds/`,
`fix-*`): setting off, main and this build each twice, presents 76-78, 150 and 200 byte-identical across all four;
setting on, two runs identical at 4:3 and at 16:9. `fix-43-off-over-on` and `fix-169-off-over-on` set the painting
over the setting on in the same present: the horizon stands where the painted one did and the high band is back.
`fix-far-sea-off-over-on-full-res` shows no stripes at 8x; `fix-high-cloud-off-over-on-full-res` a whole puff with a
soft base. `fix-motion-76-77-78`, the camera panning: a low puff's left edge steps +74 then +65 px (4K), 4.5 and 3.5 px
off halfway; the guest's tree steps +68 then +65 (1.5 off) in the same presents. Cost against main with the setting
on: GPU draws, triangles and shaded pixels unchanged; CPU +0.39 Minsn a logic frame in game-logic and +0.29 in replay
(the 601-word scene packet); on the GPU two nine-sphere passes where a puff's bound is met and three sea
intersections and eight waves per sea pixel. Spyro 1's title, 1500 frames, unchanged.

Open: the painting's sparkle path below a low sun has no counterpart; the sun stands 60 degrees up (plan 0069), where
a real sea shows no glint toward the horizon.

## User direction (2026-12-08): reshape, not stretch

User, 2026-12-08, after seeing `fix-169-off-over-on.png`: the clouds were stretched instead of reshaped, and do
not look right. The puffs were one sphere set scaled to each sprite run's box: the high band wide, blurry ellipses,
the low ones flattened, elongated blobs far bigger than the painted sprites. Each cloud takes its form from its own
painted sprite instead: its silhouette read from the backdrop's texels, built in 3D as lobes of different sizes
filling it at the sprite's own size, never a shape widened; the low clouds cumulus with sharp edges soft only at the
rim, the high band thin small streaks; neighbouring clouds not copies.

## Reshaped from the sprites (2026-12-08)

`SkyClouds` builds one form per painted sprite (runs of the same tiles are its copies), from the backdrop's own
texels through each cell's CLUT: a texel is cloud where it differs from its row's plain sky by 3 five-bit levels.
A cumulus is solid from crown to base (its pale middle is near the sky's colour). The high band keeps only its
streaks' cores, texels at least 45% of the way from the plain sky to white. The silhouette is filled with lobes
largest first by a 3-4 chamfer distance. A lobe is skipped within 0.55 of a larger one's room. Lobes are capped
at 6 texels for a cumulus, so a crown is many bumps rather than one dome, and at 4 for a wisp. The lobes keep the
sprite's own texel size, the same scale across and up, and sit on a ring 60000 units round the eye in the
sprite's painted direction. Each copy's lobes are nudged by its seed, so copies differ. Lighting: the crown is
white with the sky's tint and the base is the sky's blue. Sun transmittance has a slower second falloff for light
scattered through the cloud, so depths stay light like the painting's. The forms cache per map and atlas.

The scene's 512 lobes ride in record ops past the record's own (seven an op), because SDL's Vulkan backend binds
only 4 KiB of a uniform block. Params past that read zero, which once dropped the sea; `ParamsUniform` is now
asserted against the limit.

Proof (A00 start entry walking left to the cliff, ires 0, fps60, sink 3840x2160, presents 76-78 and 150):
- **Setting off:** byte-identical to main, at 4:3 and 16:9, two runs of each build.
- **Setting on:** two runs identical at both aspects.
- **Motion:** the low cumulus moves +70/+63 px over three consecutive presents, 3 px off halfway, which is the
  camera's own easing.
- **Cost against main with the setting on:** game-logic −0.13 and replay −0.17 Minsn/frame (forms are cached, not
  rebuilt per draw); present +0.82 Minsn/frame (the 4569-word packet); upload +8 KiB/present (the lobes); GPU
  draws, triangles and shaded pixels unchanged.

Evidence is in `scratch/clouds/`:
- `reshape-43-off-over-on.png` and `reshape-169-off-over-on.png`;
- `reshape-low-cloud-closeup.png`, the painted sprite beside its 3D form;
- `reshape-high-band.png`;
- `reshape-motion-76-78.png`.

## User direction (2026-12-09): slots, not copies of the atlas

User, 2026-12-09: the atlas clouds need not be copied. The painted sprites give only each cloud's slot:
where it stands, how big it is and how far away. Each slot gets a good-looking cloud of its own:
- **Low rows:** cumulus with a flat base and a varied, billowing top, seeded per slot from its stable identity (never
  draw order), so no two copies are alike.
- **High band:** thin, wispy streaks.
- **Lighting:** as before (white tops, sky-blue bases, isotropic, nothing stretched).
- **Cost:** no more than the sprite-shaped forms' +0.8 Minsn/frame.

## Seeded clouds in the painted slots (2026-12-09)

**What the painting still gives.** `SkyClouds` reads each run of cloud cells only for its slot: the box of its
texels that differ from the plain sky, which fixes where the cloud stands over the painted horizon and how wide and
tall it is, at 60000 world units round the eye. A cumulus slot wider than 2.5 times its height becomes a bank of
clouds side by side. Each slot and panorama repeat keys its own seed, from its first map cell, its place in the bank
and the repeat.

**What the shader builds** (psxport `SkyScene` puffs and slots, nothing a title sends but the slot):
- **Low rows:** a cumulus of 28 lobes. A base row is cut flat. The crown's lobes of many sizes sit under a billowing
  top: two towers, each with a seeded place, height and spread, over a shoulder. The towers are filled down to the base.
- **High band:** a wisp of three soft strands rising across the slot, each bent once and thinning to its ends,
  lit whole.
- **Light:** as before. Every cloud is isotropic, nothing stretched.

The per-sprite forms and their lobes in the op buffer are gone, and the packet is 857 words.

Proof (A00 start entry walking left to the cliff, ires 0, fps60, sink 3840x2160, presents 76-78 and 150):
- **Setting off:** byte-identical to main, at 4:3 and 16:9, two runs of each build.
- **Setting on:** two runs identical at both aspects.
- **Motion:** a low cumulus's edges move +70/+71 then +64/+68 px over three consecutive presents, 1.5-3 px off
  halfway, which is the camera's own easing.
- **Cost against main (the sprite forms) with the setting on:** present −0.8 Minsn/frame, replay −0.05, all threads
  −2.1; upload −8 KiB/present; GPU draws and shaded pixels unchanged.

Evidence is in `scratch/clouds/`:
- `slots-43-off-over-on.png` and `slots-169-off-over-on.png`;
- `slots-low-cloud-closeup.png`, a painted slot beside its cumulus;
- `slots-high-band.png`;
- `slots-motion-76-78.png`.

## User direction (2026-12-09): the high band's streaks

User, 2026-12-09, circling the high band's streaks in `slots-169-off-over-on.png`: these look bad. The bright,
blurry strokes read as brush smears, not clouds. The painted high band is small puffy clouds, so the high slots become
real clouds too, matching the low cumulus:
- smaller, flatter altocumulus clusters;
- seeded per slot;
- lit the same way, white tops and soft sky-blue bases;
- a little softer and lower in contrast with distance;
- no glow streaks or blur.

## The high band as altocumulus (2026-12-09)

The high slots' kind is now altocumulus (psxport `SkyScene::kAltocumulus`). Each slot holds two small flat cumulus
side by side. Each is built by the cumulus's own generator at 14 lobes with a crown three quarters as tall, scaled the
same along, up and across. It has its own seeded place, underside height and size (0.6-1.1 of its share of the
slot). Altocumulus is thinner than the low cumulus (optical depth 5 across a lobe against 9). Being farther, it fades
a fifth of the way toward the sky behind it. Lighting is the low clouds' own: white tops, sky-blue bases. The
strands are gone.

Proof (A00 start entry walking left to the cliff, ires 0, fps60, sink 3840x2160, presents 76-78 and 150):
- **Setting off:** byte-identical to main, at 4:3 and 16:9, two runs of each build.
- **Setting on:** two runs identical at both aspects.
- **Cost against main with the setting on:** equal in every perf unit (CPU phases, GPU draws, shaded pixels, upload).

Evidence is in `scratch/clouds/`:
- `alto-43-off-over-on.png` and `alto-169-off-over-on.png`;
- `alto-high-band-closeup.png`, the painted high band over the new one.

---
id: 0075
title: Better water
status: active
created: 2026-12-06
---

# 0075 — Better water

Goal G006 (`docs/project-goals.md`): every water surface the game draws, drawn with finer geometry, smooth animation
and clean transparency, under its own saved setting (`better_water`, off by default and in faithful mode).
Prior art: `external/tomba2-decomp/docs/prior-art.md` "Water" (nothing exists for Tomba; OpenGOAL's ocean and RT64's
tagged draws are the technique models). The RE of every surface: tomba2-decomp `docs/notes/water-surfaces.md`.

## Design

One water owner, `WaterSurface` (`game/render/water_surface.h`), in the session. Two settings feed it:

- **Where water is** comes from the game: a surface is a ground record of a resident area's water table (CLUT, page),
  drawn by the ground emitter in its own ordering-table slot. Sea and sky (plan 0061) adds coverage: OpenSea continues
  the shore water past its records.
- **How it is drawn** is better water's: with the setting on, each surface record is drawn as a lattice over its
  corners in the record's slot (the guest packet becomes the first cell, the rest host packets after it), so it is
  culled as the record is, ordered as it is and replayed with the scene for the in-betweens. With both settings on,
  OpenSea's continued water is drawn through the same owner, so the sea is the better water.

Nothing writes guest state; no art is added: every cell samples the record's own texture, CLUT (whose palette cycle
the replay already cross-fades) and blend.

## Steps

Each step lands on its own, proved by: setting off, presents byte-identical to main over two runs; setting on, crops
of the water over consecutive presents (60 fps, `ires=0`, sink 3840x2160) through a warp.

1. **A00 surfaces swell (done 2026-12-06).** The sea's and the town pool's records (CLUT rows 235, 227) drawn as
   lattices (GT3s barycentric) of up to 8x8 cells, split per edge as Cost says so neighbours share the edge's points.
   Three waves of world x, z and the frame tick (`ReplayClock`, blended at the replay's fraction; periods divide the
   u16 wrap) lift the lattice, pinned to the rim where the record's shade fades to 0; each corner's shade gains the
   swell's slope toward a fixed light (mean unchanged, clamped at 0xFF).
2. **Waterfalls (done 2026-12-06).** A00's falls (CLUT row 234, vertical B+F GT4 records) flow: the record's axis
   that drops most in world Y is the flow, and its tile is carried down it by moving the lattice's rows rather than
   the UVs (the row where the carried tile wraps is split, each side sampling its own end of the tile), so the flow is
   sub-pixel smooth at 60 and adds to the guest's own scroll. Two layers: one record per 30 ticks at 0.7 of the shade,
   and one per 20 ticks at 0.35, both reading the tile at the same place across the fall (read mirrored, the tile's
   transparent ragged edge holed the fall's bright side). The foam (row 210) swells with
   the pool at its full shade, without the caustic layer. Falls drawn as GT3s keep a still lattice. Cells as Cost says.
3. **Every area's water (done 2026-12-08, A06 and A0D 2026-12-09).** The per-area table from `water-surfaces.md` (rivers, lakes and pools of the other areas'
   ground lists, and the surfaces drawn by area routines other than the entity loop, owned at their draw sites).
   Found 2026-12-06 (`otattr packets` after `door`): A08's water (entries 0 and 1) is drawn by A08's field-object
   pair `0x80140FBC`/`0x801411D8` (`overlay_gt3gt4.cpp`, A00's object pair plus a UV scroll), 26 B+F GT4s at entry 1.
   It is not the ground emitter, so WaterSurface needs that pair's record layout and its scroll carried into the
   lattice's UVs. A0L's pool goes through the ground emitter's A0L copy. Its inserts must take the site the guest
   packet's vertices were stored under (`EmitMemory::placingSite`), not A00's entity loop. A06's lake is not in view
   at entries 0-3.
   Done: `WaterSurface::Source` names the leaf that listed a record. A08's scenery walker `0x8012A7CC` loads the
   scene camera block `0x1F8000F8` into GTE CR0-7 as entityLoop does, so the field pair's records are world-space;
   `OverlayGt3Gt4` hands a water record to WaterSurface only while the GTE holds that camera. The pair's scroll is a
   3x3 flipbook of 64-texel tiles (`0x80145A6E`, flag bit 2) the guest writes into the packet, so the shade reads each
   corner's UV from the packet, not the record. A0L's pool (row 247, Y -901) takes `placingSite` of its packet; row
   490, once listed with it, is the rock walls around it and is dropped. A0L is the ending: the pool is the water
   around its island, in view at entries 4 and 5.
   A06 and A0D (2026-12-09): their scenery walkers (A06 0x8013CD34, A0D 0x80113628) load the scene camera into GTE
   CR0-7 and walk the ground map's slots through their own unlit pairs (`UnlitModelEmitter`, A06 0x8013BA44/0x8013BD40,
   A0D 0x80112DE4/0x801131B0), so the records are world-space as the ground emitter's are. `UnlitModelEmitter` hands a
   water record to WaterSurface (`Source::UnlitModel`) while `WaterSurface::drawsUnderSceneCamera`, the check the A08
   field pair already made, now one owner for both. A06's lake (row 246, page 0x002C, B+F, Y -1280) takes the water
   shade; its opaque copy under it (page 0x000C) stays the guest's. It lies along sectors 2-3 well below the path and
   shows only at the foot of the picture (`warp 6/2` then `spot 6 2 3 19744 -2600 11168`). A0D's lake (row 250, page
   0x000A, opaque, Y -1024) takes `Kind::Opaque`: the record's own texel at its full share, lit by the swell, no caustic
   layer (over an opaque texel it would replace, not add); the guest's own screen wave on flag bit 4 stays. At
   `warp 13/0` 77 of its packets cover the lake around the arena. The A06 walker's lit branch (0x800BF873 set: the
   `LitModelEmitter` pair) is not covered.
   Not owned: A0E draws no lake surface. Its row 244 records (0x3D32, the 113 counted from the map) are the water-line
   rings around the arena's posts, nearly all behind the arena floor at `warp 14/0` (`otattr packets` with the
   packets' CLUT read from RAM, outlined in `scratch/water3/a0e_row244_outlines.png`); the water seen is
   `BackdropPlane`'s waterfall drawn mirrored below the waterline with its haze band, a vertical plane, so shading it
   as a surface would add what the game does not draw. A04's row 246 records (0x3DBF, page 0x002E) are a vertical
   B+F strip, x 5054-5106 at z about 15650, Y -6491 to -9546 (a falling stream, not a level surface): no packet of
   them is drawn at any of A04's nine entries after 120 frames, and the run of sectors 2-3 beside it ends in a fall
   (both spots tried there end in a game over). Its drawer is unknown; the candidate is the pair S005 names as drawn
   only under area event bit 4 of 0x800BFE56, which no warp reaches.
   Shown on Fedora (2026-12-09, `ires=0`, fps60, sink 3840x2160, unpaced, presents 1-8 from `warp 13/0` + 100 frames
   and the A06 spot above + 150): off, every present byte-identical to main 5dad5fd4 at A0D, A06 and A08 entry 1,
   main and the change each run twice; on, the two runs identical, and at A08 entry 1 identical to main's on (the
   moved camera check). The shade's own change (on less off) moves on every present, in-betweens included: mean
   2.31, 1.85, 1.83, 2.56, 2.99, 1.78, 1.73 grey levels a present over the A0D lake crop, 0.89-1.87 over A06's.
   On against off at A0D, all-threads instructions a logic frame 1.031x; draws a present 62 to 104 (each surface
   packet breaks the batch). Crops: `scratch/water3/a0d_still_off_on.png`, `a0d_motion_off_on.png`, `a06_*`.
   Shown on the Ally (2026-12-08, `ires=0`, fps60, sink 3840x2160, unpaced, 120 frames from warp states, presents
   100-103, two runs each): off, byte-identical to main d548a570 at the town, sea, A08 entry 1 and fall, A00 sea
   fall and A0L entries 4 and 5; on, the two runs identical. On against off, all-threads instructions a logic frame: A08 entry 1 1.010x,
   A08 fall 1.000x, A0L entries 4 and 5 1.000x (`scratch/water2/look/a8-cmp.png`, `a21-4-cmp.png`, `a21-5-cmp.png`).
4. **Objects in the water (done 2026-12-08).** Ripple rings from what the game places in it: Tomba's water floor contact
   (`Tomba_waterFall` 0x8006762C splashes, A08 `Waterfall_tombaContact` 0x8010D334) and the splash objects, as
   damped circular waves added to the swell at their world place and tick.
   Done: `WaterSurface::sync` at each frame boundary reads the effect node pool for the area's splash pair
   (tomba2-decomp `water-surfaces.md`), and Tomba's G block for his entry (hazard substate 3, thrown back, or 4, the
   fall) and his swim (a wake ring each 10 ticks he moved). Up to eight rings (`SurfaceScene::kRipples`, the oldest
   replaced; rings started on one tick within 64 units are one, the larger) go into the walk's scene with ages from
   `ReplayClock`; record.frag adds each to the swell's height and slope as a sine behind its front, damped with age
   and behind the front. A ring grows at 60: at the A00 sea fall its width grows 7-8 pixels a present, real and
   in-between alike (`scratch/water2/look/rip-cmp.png`, `a0-fall-cmp.png`).
   Shown on the Ally (2026-12-08, `ires=0`, fps60, sink 3840x2160, unpaced, 120 frames from warp states, presents
   100-103, two runs each): off, byte-identical to main d548a570 at the town, sea, A08 entry 1 and fall, A00 sea
   fall and A0L entries 4 and 5; on, the two runs identical. At the A00 sea fall on against off 1.028x, the town 1.019x all-threads
   instructions a logic frame.
5. **Second caustic layer (done 2026-12-06, ahead of 2-4).** Step 1 alone read the same as the original in a still:
   the additive blend sits near white over the shore, so the swell's light was lost. Now the record's lattice draws at
   0.7 of its shade and the record's tile is drawn again at 0.35 on a world square lattice of 330 units (about half
   the records' scale), cut from the record's own cells (so it follows the same surface and swell), lifted 3 units
   toward the eye along the view ray, and drifting by moving its geometry: whole lattices over the tick's wrap, so the
   drift is sub-pixel smooth and carries over the wrap. Where its tile shrinks under 32 pixels it fades out by 16, and
   the record's own layer takes back its share. The slope light is 6x the slope,
   with room under white. Blends tried at the player's settings: B-F for the second layer tints the sea red
   (subtracting a cyan tile), mode 3 and equal additive shares wash it white; these shares keep the original's veins,
   add the second scale and show the swell.
6. **The sea through the owner (done 2026-12-08).** OpenSea's near water (`OpenSea::nearSea`) drawn by WaterSurface's lattice when both
   settings are on, so the sea swells and is lit as the shore water is.
   Done: the per-pixel shade replaced the lattice, so `WaterSurface::level` gives the near caustic quads a level
   `SurfacePolygon` at their height and `shadeHosted` inserts it after the walk's scene at OpenSea's own site and slot.
   Shown on the Ally (2026-12-08, `ires=0`, fps60, sink 3840x2160, unpaced, 120 frames from warp states, presents
   100-103, two runs each): off, byte-identical to main d548a570 at the town, sea, A08 entry 1 and fall, A00 sea
   fall and A0L entries 4 and 5; on, the two runs identical. At the sea state on against off 1.032x all-threads instructions a logic frame
   (`scratch/water2/look/sea-cmp.png`).

## Cost

Issue 0121: the fixed 8x8 lattice and the caustic cut to each record's outline drew about 120 host packets per record
(23.5k a field at the pump), so far water cost 3x a frame's instructions and its thin folded cells synced the target
1,800 times a present. Now an edge takes the power-of-two cell count its world length needs (at most 8), halved while
its cells would span under 8 screen pixels, along it or across the surface as a low eye flattens it, with the odd points morphed toward their neighbours' midpoint over the
last halving so nothing pops; an edge shared by two records projects the same and so splits the same, and a lattice
finer than one of its edges merges its extra points on that edge into the edge's own. The caustic fades with its
tile's size (step 5). A fall's two layers split their edges the same way, plus the seam row; the edges'
points on its sides are merged as the lattice's are, never back over the seam. About 11 packets per record remain at
the pump; the cost follows screen size, not record count.

Per pixel (2026-12-08). The lattice still cost 1.98x water-off at the report-1 waterfall spot (issue 0121, Per
pixel), where much of the water lies behind the cliffs and only costs. Now a water or foam record stays the guest's one
packet: `WaterSurface::shade` puts one psxport `SurfaceScene` a walk at the table's far end (the GTE camera, the three
waves' phases from `ReplayClock`, the slope light, the caustic tile's drift and fade) and a `SurfacePolygon` before the
record's packet (its plane, or a bent quad's two as the GPU splits it, its shares and its caustic tile). record.frag
casts each pixel's view ray onto the plane, steps once toward the swelled surface, lights the shade by the slope, and
draws the record's texel and the caustic tile repeated on world x and z through the record's own blend, so the swell
moves the light and the caustic without moving geometry. A fall does not swell, so its two flowing layers are split only
where the carried tile wraps (at most four packets). Only records too steep for a plane keep the lattice.

Tried and dropped: drawing each depth slot's caustics after its run of water records (runs of water records sharing a
slot are short, about 3% fewer target syncs), and redrawing cells that fold on screen around another diagonal (the far
folds come from snapping, which the floats cannot see).

## Limits

Packet UVs are whole texels, so a lattice corner's UV rounds to the nearest texel (up to half a texel off the
record's affine map inside a cell). An edge's cell count changes with its screen length, morphed over one halving.

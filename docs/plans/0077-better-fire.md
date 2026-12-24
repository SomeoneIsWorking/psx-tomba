---
id: 0077
title: Better fire
status: done
created: 2026-12-06
---

# 0077 — Better fire

Goal G007 (`docs/project-goals.md`): the game's fire (torches, burning objects, fire attacks and their particles)
drawn with more detail than the original: smoother flame shapes and gradients, more particles, under its own saved
setting (`better_fire`, off by default and in faithful mode). User, 2026-12-06: asked for a better-fire plan,
then noted that the second level has many burning things to test on. The second level
is area 1, Large Mine Underground (A01; the map screen's second region, areas 1-3 and 9). Prior art:
`external/tomba2-decomp/docs/prior-art.md` "Fire" (nothing exists for Tomba). The RE: tomba2-decomp
`docs/notes/fire.md`.

## Design

One fire owner, `BetterFire` (`game/render/better_fire.h`), in the session, entered from the effect node's draw
(`FxSpriteAnchored`, animated quads `0x800286CC`) after the guest stamps the frame:

- **Where fire is** comes from the game: an effect node of a fire kind (A01's flames: update `0x8012E1B4`), its anchor,
  scale pair, state and frame script as the guest leaves them. It appears, moves and goes out with the node: the
  guest's own packet stays the first one drawn, in the anchor's bucket, and every added packet is a host packet after
  it in that slot, so it is culled, ordered and replayed for the in-betweens as the guest's is.
- **How it is drawn** is better fire's, since step 8 procedural (step 8 below); before it: the flipbook cross-faded between the last two ticks' cells a quarter tick
  behind the guest (every present, real or in-between, mixes two cells three to one, so none is sharper than its
  neighbour; under the flames' additive blend a cross-fade is exact), the re-rolled height blended across an
  in-between, and embers: small copies of the flame's own frame rising from it, each a pure function of the
  frame tick (`ReplayClock`), the node and its index, so they need no stored state and are smooth at any rate.

Nothing writes guest state, and no art is added: every packet samples the flame's own cell, CLUT and blend, and the
smoothed cells (step 2) are derived at run time from the uploaded sheet.

## Steps

Each step lands on its own, proved by: setting off, presents byte-identical to main over two runs; setting on, crops
of the fire over consecutive presents (60 fps, `ires=0`, sink 3840x2160) at `warp 1/14`, where eight flames burn
(a large one on the left, torches on the right).

1. **A01's flames cross-fade, with embers.** Kinds 0x201-0x203: cross-fade, blended height, embers by flame width.
   Done 2026-12-06 (below).
2. **Smoother cells, the cross-fade folded in.** The flame's 64x64 texel cell shows its texels as blocks at 8x. On
   the first real draw of a flame whose sheet is readable (one live upload, one 4-bit page and CLUT, every used CLUT
   entry semi-transparent), its cells are resolved through the CLUT and smoothed by a cubic B-spline at 4 atlas
   pixels a texel, each cell clamped at its own edge, and drawn through psxport's texture replacement
   (`TextureReplacements`, psxport plan 0204) as art covering only the sheet. The art has four phases of the logic
   frame, each cell k holding share s of itself and 1 - s of cell k - 1 (the script's previous frame), s the phase's
   moment a quarter tick behind; the planner picks the phase by the record's moment (1 real, t in an in-between).
   The guest's own packet then draws the cross-fade, and step 1's second packet and colour scaling are not made. The
   art is semi-transparent wherever it covers, so the smoothed edge adds onto what lies behind; an empty entry is
   black, which adds nothing. Done 2026-12-08 (below). The tick a flame lights shows the blend with the frame before
   it, as every other tick does.
3. **Sway.** Done 2026-12-08 (below). Under the art, the flame's packet cut into rows across its height (8, halved
   while a row would be under 8 native pixels), each a parallelogram shifted by a wave of the frame tick and the node,
   none at the base and 3 frame units at the tip; row edges lie on whole texel rows, so each row's texture runs
   exactly as the whole quad's. The guest's packet becomes the top row (its vertices keep their places) and the rest
   follow it in its slot; rows share edges only, so none reads what another wrote.
4. **Dropped 2026-12-08: A01's kind 0x200 is not fire.** Its cell is a grey bubble with a highlight that rises and
   swells as its palette fades to the rim (tomba2-decomp `docs/notes/fire.md`), so it is not part of this plan.
5. **Dropped 2026-12-08: MAIN's kind 6 is not a flame.** Its cells are orange rays and pink petals added, green
   petals subtracted: a starburst (tomba2-decomp `docs/notes/fire.md`).
6. **Every area's fire.** Every overlay scanned for rows drawn by `0x800286CC` and for records on A01's sheet: the
   only other flame is A06's blue fire (update `0x8013FBD0`, `warp 6/3` and `6/4`), the same 4x2 sheet of 64x64 cells
   (page 0x2E, CLUT 0x3FBF), each frame held two ticks, its scale pair a sine wobble. Flames become a table of kinds
   (update, overlay, ticks a frame holds); both halves of the scale pair blend in an in-between. A held frame's art
   phase cannot come from the record's moment, since a cell's two ticks look alike and each node's script starts at
   its own tick, so psxport gains a per-primitive art moment: the title names it by packet address as the draw runs
   (`(ticks since the cell changed + t) / hold`, from BetterFire's per-node notes), the frame record copies it to the
   primitive as `outlineFont` is, and the planner picks the phase by it. The bake's share is
   `clamp((phase + 1) / phases - 0.25 / hold)`, a quarter tick behind across the whole hold: A01's presents show 0.25
   and 0.75 of the new frame, A06's four show 0.125, 0.375, 0.625 and 0.875, each the same step from the last. Done
   2026-12-08 (below); the moment is not saved, as the record's own is not.
7. **Sprite flipbook fire.** The rest of the game's fire is not effect nodes on the animated-quads draw but
   flipbooks the scaled-sprite writer (`ScaledSprites`, `0x80027A4C`) stamps: 8-byte records after a page | CLUT word,
   one frame a tick (a frame is the records up to the end bit, a held cell repeated records), each owner's draw keeping
   the returned cursor. Found 2026-12-09 by scanning MAIN and every overlay for such words followed by records and
   rendering their cells through the CLUT with each area's VRAM resident, then checking each warm additive one in the
   running port (census below). Each fire flipbook is a row of a table by its record list (in MAIN or a named
   overlay, resident): `BetterFire::dressSprites`, called by `ScaledSprites::stamp` after it links a frame, finds the
   frame in its list and
   - smooths the list's additive cells (page blend B+F, semi-transparent) into one-phase art per sheet and CLUT, every
     flipbook drawn from the sheet adding its cells (flipped cells merged), refused when anything between the cells
     is opaque;
   - cross-fades the frame with the one before it (before its run of repeats; for a list its owner restarts, the
     last), a quarter tick behind as step 1: the guest packet's colour takes share s of the record's shade and a host
     packet after it in its slot draws the earlier cell at 1 - s, placed by the earlier record's own corners around
     the same anchor and scales. s is `((repeat + moment) / run) - 0.25 / run`, moment 1 real and t in an in-between.
   Several flipbooks share a sheet in different orders, so the cross-fade cannot be baked into the art as step 2
   does. Solid records in a frame (the boulder's rock) are left as they are. No embers or sway yet. Done 2026-12-09
   (below).
8. **Procedural fire replaces steps 1-3, 6 and 7.** User, 2026-12-16: the cross-fades read as blurry and glitchy,
   and A01's cave walls cut them diagonally. Every flame the table names (both animated-quads kinds and every sprite
   flipbook) now has its guest packet replaced by a NOP in its slot and is drawn by psxport's `FlameShade` (a
   host-only record entry) over a bound quad after it: domain-warped value-noise fbm eroding a teardrop (a flame) or
   an expanding ball (a one-shot flipbook: a burst, aged by its frame), a three-stop ramp from the cell's own CLUT
   entries sorted by luminance (so A06 stays blue) at the guest's shade, sparks by width (at most 8), Bayer-dithered
   and added (B+F). Time is the replay clock's ticks, the seed the node (or the flipbook's list and owner), life the
   ticks since BetterFire's notes first saw the node; A01's re-rolled height is held at its kind's base (the noise
   flickers it) and A06's wobble blends in an in-between. The bound is placed nearer than the anchor by 200 view units
   plus the fire's half width, tested and never written (`DepthOrder::Tested`), and the planner moves it after the
   last later depth writer that overlaps it; with depth off it draws in its slot, untested. The glow below the foot
   ends at the guest cell's foot. Steps 1-3, 6 and 7's cross-fade, bake, art, sway and embers are deleted, with
   psxport's per-primitive art moment (no other user). Done 2026-12-16 (below).

## Census of the game's fire (2026-12-09)

| fire | identity | owner | status |
|---|---|---|---|
| A01's flames | effect kinds 0x201-0x203, update `0x8012E1B4` | animated quads | steps 1-3 |
| A01's flying pigs: the carried flame and the breath | objects drawn by `0x8012E868`, updates `0x80133D74` and `0x80133958` (tag 0) | object quads | plan 0163 |
| A06's blue fire | update `0x8013FBD0` | animated quads | step 6 |
| Flame Pig's flame on its model part (A0A) | kind 0xB01, update `0x80111264`, list `0x8011BF30` (16 cells, page 0x2B, CLUT 0x37B3, restarted) | sprites | step 7 |
| Flame bursts (A0A) | kind 0xB09 (`0x80113D4C`), list `0x8011C22C`; the fire wall's followers (mover 0x49, tick `0x80118158`, draw `0x80113B78`), list `0x8011BFB4`; page 0x2C, CLUT 0x3733 and 0x3773 | sprites | step 7 (the burst shown; the fire wall not reached in 1200 frames) |
| Burning boulder (A0A) | rolling (`0x80113C70`, list `0x8011C090`) and rising (kind 0xB07, `0x80113A20`, list `0x8011C114`): a flame cell (page 0x29, CLUT 0x36F3, flipped each other frame) over the rock | sprites | step 7 |
| Tomba burning | MAIN kind 0x25 (`0x80032F98`, spawned by `0x80058304` on Tomba's status), lists `0x8009E378` / `0x8009E730` by his facing | sprites | step 7, not reached |
| MAIN's burst sheet | page 0x1E / 0x16, CLUTs 0x7C38 / 0x7C14: kinds 0x14, 0x15 (`0x8009DFF4`, `0x8009E190`, draw `0x8002BC9C`), 0x2D and 0x37 (`0x8009E8D0`, 0x37 one CLUT row on; spawned in A05-A09), 0x2E (`0x8009EA14`, blue, `0x80080750`), 0x1A / 0x23 (`0x800A0C58`, a glow, a bat and a flame a frame); A01's kinds 0x205 (`0x80137B74`) and 0x208 (`0x80137CB0`) | sprites | open: not reached (spawned with computed kinds: hits and defeats); the same cells in other CLUTs are smoke and magic, which art per CLUT keeps apart, so each is a table row once shown |
| A00's small flames | lists after `0x8014AC14`, `0x8014AD08`, `0x8014AF1C` (page 0x0E, CLUT 0x303F) | sprites | open: owner not found |
| A0A's volcano eruption | one quad of a particle image (page 0x2D, CLUT 0x3FFE) | — | not a flipbook: lava spray, left as drawn |
| A01's kind 0x200, MAIN's kind 6 | | | not fire (steps 4, 5) |

Fire attacks: the Flame Pig's are the flame, the bursts, the fire wall and the boulder above. Which of Tomba's weapon
hits or defeats spawn MAIN's bursts was not traced (their kinds are computed). No debug option arms them: the pig attacks on its own once
`boss 0` (or `scratch/boss/arena10/arena10.state`) starts the fight, so the proof runs reach them by frame count from
the state, health held by writing `0x800E7FEE`.

## Cost

Better water's first version cost 2.6 times the frame and filled the host-packet store (issue 0121) until its cells
followed screen size (7d3aff8d). Fire's detail follows the flame's projected size from the start: a flame adds
embers in one lane per 8 native pixels of its width (and per 16 frame units), at most 12, and none while it is
smaller; since step 2 the cross-fade costs no packet (step 1's took one). Its CPU is the embers' arithmetic per drawn
flame and the art's bake once per sheet; nothing scales with ires. Measured with `PSXPORT_DEBUG=perf`
against the setting off at the same place (`perf-units`): `[perf] cpu` instructions per logic frame by phase, `[perf]
gpu` draws, triangles and covered pixels per present, and the host packets per present.

Step 1, Ally, 2026-12-08, on main 399ea6e6: from a state at `warp 1/14`, 300 logic frames (600 presents), unpaced, `ires=0`, fps60,
sink 3840x2160, one run off and one on:

| | off | on |
|---|---|---|
| cpu frame, total | 19380 Minsn | 19535 Minsn (+0.8 %) |
| cpu replay, total | 7029 Minsn | 7063 Minsn (+0.5 %) |
| cpu render thread, total | 4259 Minsn | 4522 Minsn (+6.2 %) |
| gpu draws, p50 per present | 52 | 70 |
| gpu target syncs, p50 per present | 11 | 26 |
| gpu triangles, p50 per present | 1.81 k | 1.90 k |
| gpu covered pixels, p50 per present | 15.3 M | 16.3 M (+6 %) |

The syncs are the open cost. Each added layer is additive (B+F), so it reads its destination, and on a target without
ordered in-pass reads the record rasterizer syncs before a draw that reads what the batch already wrote
(`RecordRasterPlan::syncs`). The cross-fade lies exactly on the guest's packet and the embers on the flame, so a flame
adds about two syncs. Step 2 folds the cross-fade into the flame's own draw, removing its packet and sync.

Step 1 shown (same place and settings, `seq.cmd`: the state loaded paused, 30 frames stepped, then 8 consecutive
presents): off, the 8 presents byte-identical to main 399ea6e6, main and the change each run twice and each pair
identical, and the two runs on identical to each other. On, every present shows a different mix of two frames where off repeats each frame for two presents, and
the embers rise above each flame on every present. Crops, top row off and bottom row on: `scratch/fire/torch.png` (a
torch), `scratch/fire/big.png` (the large flame).

Step 2, Ally, 2026-12-08, on main 66e12dd4 (psxport 5367df3f), same place, settings and runs. psxport main had moved
since step 1: a destination read the batch already wrote is now a render pass break with a copy of the target, not an
in-pass sync, so target syncs read 0 and the cost shows as render passes and texture copies. Step 2 as first built
(embers from 0.5-0.9 of the flame's height) took 21 render passes and 135 copies a present against off's 12 and 80,
and 26 % more render-thread instructions: each ember read pixels its flame or another ember had just written. Embers
now rise in lanes of 16 frame units from just above the flame's quad (its top edge read from the guest packet), each
lane's embers sharing one life and spaced by at least their height, so none overlaps the flame or another ember:

| | off | on |
|---|---|---|
| cpu frame, total | 19446 Minsn | 19774 Minsn (+1.7 %; the art's one-off bake about 98 Minsn of it) |
| cpu render thread, total | 5506 Minsn | 5926 Minsn (+7.6 %) |
| gpu draws, p50 per present | 52 | 52 |
| gpu pipeline binds, p50 per present | 36 | 44 |
| gpu render passes, p50 per present | 12 | 12 |
| gpu texture copies, p50 per present | 80 | 78 |
| gpu covered pixels, p50 per present | 15.3 M | 15.5 M |

The art is 1020x512 atlas pixels a phase, four phases side by side (8 MB), uploaded once when it is made. The
smoothed flame samples it through record.frag's full variant, so its draws bind that pipeline (the 8 binds).

Step 2 shown (`seq.cmd`, 8 consecutive presents): off byte-identical to main 66e12dd4, main and the change each run
twice, each pair identical; on, the two runs identical. The large flame shows smooth gradients and edges where step 1
showed its texels as 8x blocks (`scratch/fire/bigfull3.png`: top step 1, bottom step 2); embers rise above the
torch on every present (`scratch/fire/torch.png`: top off, bottom on). Spyro 1, built on the same psxport, ran 900
frames hidden at 60 fps with no error.

Step 3, Ally, 2026-12-08, on main 2f5a9ec7, same place, settings and runs:

| | off | on |
|---|---|---|
| cpu frame, total | 19468 Minsn | 19870 Minsn (+2.1 %, the bake's 98 Minsn included) |
| cpu render thread, total | 5498 Minsn | 6003 Minsn (+9.2 %) |
| gpu draws, p50 per present | 52 | 54 |
| gpu pipeline binds, p50 per present | 36 | 46 |
| gpu render passes, p50 per present | 12 | 12 |
| gpu texture copies, p50 per present | 80 | 77 |

Shown: off byte-identical to main 2f5a9ec7, main and the change each run twice, each pair identical; on, two runs
identical; the large flame's rows move present to present with no seam between them (`scratch/fire/sway8.png`, 8 presents on).

Step 6, Ally, 2026-12-08, on main b25c6454 (psxport 3c397ad2), A06 at `warp 6/3` (one blue fire, drawn large on
the face at the left of the screen), 300 logic frames from a state there, same settings:

| | off | on |
|---|---|---|
| cpu frame, total | 11424.6 Minsn | 11612.8 Minsn (+1.6 %, the bake included) |
| cpu render thread, total | 4248.7 Minsn | 4404.3 Minsn (+3.7 %) |
| gpu draws, p50 per present | 63 | 63 |
| gpu pipeline binds, p50 per present | 23 | 23 |
| gpu render passes, p50 per present | 12 | 12 |
| gpu texture copies, p50 per present | 112 | 113 |

Shown: off byte-identical to main at A06 and at A01 (`warp 1/14`), main and the change each run twice, each pair
identical; on, three runs identical. The blue fire's glow is smooth where off shows its texels as blocks, and its
change from present to present is even across the hold (mean change over the flame, 8 presents, on Fedora: off 0, 11.5, 1.2,
3.0, 1.8, 10.3, 0.8, a step each time the guest changes frame; on 4.1, 8.0, 4.2, 4.2, 4.5, 5.0, 5.1;
`scratch/fire/blue8.png`). Spyro 1, built on the same psxport, ran 474 fence steps hidden at 60 fps with 36 replayed
in-betweens and no fault.

Step 7, Fedora, 2026-12-09, on main aaa316e6 (psxport unchanged), the Flame Pig fight from
`scratch/boss/arena10/arena10.state` loaded by command at a paused frame, health written every 60 frames, 549 logic
frames, unpaced, `ires=0`, fps60, sink 3840x2160, one run off and one on (the fps60 present dump adds the same encode
cost to both):

| | off | on |
|---|---|---|
| cpu game-logic, total | 6403 Minsn | 6716 Minsn (+4.9 %: four one-off bakes, about 200 Minsn in the frame of the largest) |
| cpu frame, p50 | 29.36 Minsn | 29.62 Minsn (+0.9 %) |
| cpu render thread, total | 5760 Minsn | 5967 Minsn (+3.6 %) |
| gpu draws, p50 per present | 16 | 17 |
| gpu target syncs, p50 per present | 4 | 5 |
| gpu render passes, p50 per present | 1 | 1 |
| gpu pixels, total | 16347 Mpx | 16505 Mpx (+1.0 %) |

Step 7 shown (8 frames, 16 presents each, every present dumped): at frames 76-83 (a flame burst over the boulder's
shards), 240-247 (the flame on the pig's foot) and 536-543 (the burning boulder) off is byte-identical to main
aaa316e6 on every present, main and the change each run twice and each pair identical; on, two runs identical. On,
the flames' cells are smooth where off shows 8x texel blocks, and the change from present to present is even where
off steps each real present (mean change over the burst crop, off 7.2, 30.8, 7.5, 25.2; on 10.3, 22.5, 9.9, 25.9;
over the foot flame off 11.4, 13.4, 11.3, 13.1, on 11.7, 12.5, 11.8, 12.3). Crops, top row off and bottom row on, in
the main checkout's `scratch/fire2/`: `burst.png`, `foot_fireball.png`, `boulder.png`.

## Limits

The record target is 15-bit: each share of a cross-faded texel truncates to 5 bits, so each share is one shade step
over its exact value, which keeps the pair's sum at the original's within a step. A faint gouraud glow would band on
that target, so there is none.

A sprite flame's cross-fade is a second packet over the first, additive over additive, so where the record
rasterizer cannot read its target in the pass it syncs (one more a present at the fight). A sheet with an opaque
texel between its flame cells gets no art (logged), since the art is semi-transparent wherever it covers.

Step 8, Fedora, 2026-12-16 (uncommitted on main), unpaced, `ires=0`, fps60, sink 3840x2160, from a state at
`warp 1/14`, 300 logic frames (602 presents), `PSXPORT_DEBUG=perf`, one run off and one on:

| | off | on |
|---|---|---|
| cpu frame, total | 15029.7 Minsn | 15123.6 Minsn (+0.6 %) |
| cpu render thread, total | 3999.4 Minsn | 4073.3 Minsn (+1.8 %) |
| gpu draws, p50 per present | 52 | 51 |
| gpu render passes, p50 per present | 1 | 1 |
| gpu pixels, total | 9147.6 Mpx | 9507.9 Mpx (+3.9 %) |

Shown: off, two runs byte-identical to each other over 6 presents (the build without the change not run); on, A01's
fire-spirit blob (`scratch/i0139/enemy.state`), the eight flames at `warp 1/14`, A06's blue fire (`warp 6/3`, its
ramp blue from its CLUT) and the Flame Pig's burst over the boulder (`boss 0`, 152 frames on) change on every
present with no cell blocks (`scratch/fire3/on6/strip.png`, `w114on2/{big,torch,right}.png`, `a06on/cmp.png`,
`pig1/burst_off_on.png`, off on the top row).

### Step 8 reshaped (2026-12-16)

User, 2026-12-16 (Fedora), on step 8's first flame over A01's fire spirit: "I don't really like it", and of the big
column "...". It was one pale teardrop, white at its foot, washing over the spirit's face. The flame was designed in an
offline numpy copy of `record.frag`'s noise before going back in: a coarse sway bending it more the higher it reaches,
4-octave licks stretched up the flame eating the body harder as it rises, a body tapering to a point from a rounded
foot faint enough that what burns shows through, a crisp edge. The ramp's CLUT colours are pushed 1.7x from their grey
and the top stop taken at 0.8, so a near-white palette no longer reads beige. Checked at `warp 1/14`: the spirit's face
clear under licking tongues, the column in streaked tongues. Also checked at A06 (`warp 6/3`, better fire on): the blue fire stays blue from its CLUT, smooth
with tongues rising off its top (`scratch/fire9/a06on/crop.png`). The Flame Pig's burst was not rechecked on the reshape:
both runs from `scratch/boss/arena10/arena10.state` stalled at the state load.

### The player's reports (2026-12-22)

- Issue 0151: time is `PlayClock`'s (`game/render/replay_clock.h`): the frame tick runs on under the pause menu, so ticks
  count only while the page gate `0x1F800136` is 0. A flame first drawn while a page holds the game (a state loaded
  there) is already lit.
- Issues 0149 and 0152: A01's flames that fill their cells, the crawling slime's (kind 0x203) and the pillar over the
  lava (sub-kind 2), use psxport's `FlameShade::kPlume`: an egg-shaped body fitted to the sheet's eight cells (widest a
  third of the way up, half its width at two thirds, rounded under the foot), its top torn into tongues. Every other
  flame keeps the tapering tongue.
- Issue 0155: a fire is no longer moved past a nearer opaque polygon that writes no depth.
- Issue 0139 (2026-12-24): nor past any opaque primitive wholly nearer than the place it stands at (not the nearer depth
  it is tested at), depth writer or not.

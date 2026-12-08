---
id: 0077
title: Better fire
status: done
created: 2026-12-06
---

# 0077 — Better fire

Goal G007 (`docs/project-goals.md`): the game's fire (torches, burning objects, fire attacks and their particles)
drawn with more detail than the original: smoother flame shapes and gradients, more particles, under its own saved
setting (`better_fire`, off by default and in faithful mode). User, 2026-12-06: is there a better-fire plan?,
then the second level has many burning things to test on (its index unknown). The second level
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
- **How it is drawn** is better fire's: the flipbook cross-faded between the last two ticks' cells a quarter tick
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

## Limits

The record target is 15-bit: each share of a cross-faded texel truncates to 5 bits, so each share is one shade step
over its exact value, which keeps the pair's sum at the original's within a step. A faint gouraud glow would band on
that target, so there is none.

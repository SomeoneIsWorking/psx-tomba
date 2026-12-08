---
id: 0077
title: Better fire
status: active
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

Nothing writes guest state; no art is added: every packet samples the flame's own cell, CLUT and blend.

## Steps

Each step lands on its own, proved by: setting off, presents byte-identical to main over two runs; setting on, crops
of the fire over consecutive presents (60 fps, `ires=0`, sink 3840x2160) at `warp 1/14`, where eight flames burn
(a large one on the left, torches on the right).

1. **A01's flames cross-fade, with embers.** Kinds 0x201-0x203: cross-fade, blended height, embers by flame width.
   Done 2026-12-06 (below).
2. **Smoother cells.** The flame's 64x64 texel cell shows its texels as blocks at 8x. Each cell smoothed at run time
   from its own texels and drawn through psxport's texture replacement (`TextureReplacements`, psxport plan 0204),
   so the shape's edges and gradients follow the output's resolution. No new art: the replacement is derived from the
   uploaded page.
3. **Sway.** The flame cut into horizontal rows by its projected height (rows halve under 8 native pixels, as water's
   cells), each row shifted by a wave of the frame tick and the node, zero at the base and largest at the tip; each
   row a parallelogram, so its affine mapping is exact.
4. **A01's rising particles** (kind 0x200, `0x8012E014`, drawn by `0x800288AC`): the draw owned natively, then
   cross-faded and given embers' trails.
5. **The fire burst** (MAIN kind 6, update `0x800330AC`): its multi-quad frames cross-faded per quad.
6. **Every area's fire.** The per-overlay kind tables of `0x80028E10` read for fire kinds (the town's torches in A00,
   the fire pig's arena, fire attacks), each added as its own row, as water's per-area table.

## Cost

Better water's first version cost 2.6 times the frame and filled the host-packet store (issue 0121) until its cells
followed screen size (7d3aff8d). Fire's detail follows the flame's projected size from the start: a flame adds one
host packet for the cross-fade and one per 4 native pixels of its width in embers, at most 12, and none while it is
smaller. Its CPU is the embers' arithmetic per drawn flame; nothing scales with ires. Measured with `PSXPORT_DEBUG=perf`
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
adds about two syncs. Step 2 can fold the cross-fade into the flame's own draw: a derived cell per pair of frames and share
sampled in one packet, which removes the cross-fade's sync and packet.

Step 1 shown (same place and settings, `seq.cmd`: the state loaded paused, 30 frames stepped, then 8 consecutive
presents): off, the 8 presents byte-identical to main 399ea6e6, main and the change each run twice and each pair
identical, and the two runs on identical to each other. On, every present shows a different mix of two frames where off repeats each frame for two presents, and
the embers rise above each flame on every present. Crops, top row off and bottom row on: `scratch/fire/torch.png` (a
torch), `scratch/fire/big.png` (the large flame).

## Limits

The record target is 15-bit: each share of a cross-faded texel truncates to 5 bits, so each share is one shade step
over its exact value, which keeps the pair's sum at the original's within a step. A faint gouraud glow would band on
that target, so there is none.

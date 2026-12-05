---
id: 0072
title: Open model parts
status: in-progress
created: 2026-12-03
---

# 0072 — Open model parts

User, 2026-12-03, Fedora, on issue 0098 (the bird's pole, an open model seen from its open side): "Back faces
everywhere, this could also explain the huge gaps when viewing the village from away (with extended draw)". The
choice it answered: draw the back faces of every open model, at every aspect.

User, 2026-12-03, Fedora, on the first build (back faces drawn, the pole a hollow trough with a notch at its foot):
"this is not right right? (pole/ground)", then "Fix it".

User, 2026-12-03, Fedora, after the convex closure landed: "Sorry I misunderstood you before, I don't want backfaces
on anything, you should instead fix the geometry for things that are open on the back". No part draws back faces; a
part open on its back gets its geometry closed.

## What it draws
A model part is a GT3 run and the GT4 run after it (A00's `FUN_80146478` and A08's walker `FUN_8012A7CC` both call the
two leaves back to back on one block). A part is open when some edge of its polygons, by corner position, belongs to
only one of them. Retail modelled only the sides its 4:3 camera sees. An open part is one of two kinds:

- Convex: every face lies on the part's convex hull. It is a solid with faces missing, and it is drawn closed. Each
  missing hull face is covered by the part's faces behind it, projected onto it, with their own texture and colours.
  On a convex solid each point of a missing face has exactly one face behind it, so the projections tile it once. The
  bird's pole (0098) is this: a V of two faces whose open side shows only in the wide margin.
- Anything else (a flat card, a concave shell) has no closing rule yet and stays as retail drew it. Back faces are
  never drawn: they show an open shell's inside (the trough the pole first was). Each such part that shows open in
  play gets its own closing rule here.

Closed parts are unchanged.

## How
- `OpenParts` (`game/render/open_parts.h`) owns both rules. It reads a part's faces, classifies the part once per
  geometry (cached by list address, keyed on a hash of the corners), and builds the caps of a convex part: the source
  record with its corners moved, corners 1 and 2 swapped with their u, v and colour nibbles where the projection
  reversed the winding. It draws a cap by rerunning the leaf's own record body over host memory, with the cap's
  record bytes provided there, and links the packet as a host packet first in its OT bucket
  (`HostPackets::insertAfter`). Guest RAM, the GTE and the guest's OT stay as the guest left them.
- The GT3 leaf holds its run and whether it dropped a face. The GT4 leaf classifies the part when either run dropped
  a face and draws its caps. A cap that faces away is dropped by the body's own backface test.

## Phases
1. `OpenParts` and A00's object pair `OverlayGt3Gt4` (A00, A07, A0L, A08). Done 2026-12-03. Proof: the pole under the
   bird at report `20261202-142501`'s state, solid with a straight foot (`scratch/i0098/cap3/pole.png`); 4:3 unchanged.
   Cost at that state, two runs per build: 157.13 → 159.25 Minsn per logic frame, draws 357.3 → 358.3 and triangles
   3.08k → 3.11k per present. Drawing every open part's back faces instead cost 169.8 and showed the pole hollow.
2. The village seen from afar with the extended draw (A00's ground `OverlayGroundGt3Gt4` and the town's objects):
   trace what leaves the gaps, then close that geometry. Proof: the town from the cliff top at report
   `20261202-140946`'s state, draw distance 100: no sea through the town.
3. The `ModelPacket` emitters (`UnlitModelEmitter`, `LitModelEmitter`, `SwayModelEmitter`, `FogModelEmitter`,
   `SubdividedGround`), for the other areas.

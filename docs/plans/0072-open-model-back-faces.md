# 0072 — Back faces of open models

User, 2026-12-03, Fedora, on issue 0098 (the bird's pole, an open model seen from its open side): "Back faces
everywhere, this could also explain the huge gaps when viewing the village from away (with extended draw)". The
choice it answered: draw the back faces of every open model, at every aspect.

## What it draws
A model list is open when some edge of its polygons is used by only one of them. Retail modelled only the sides its
4:3 camera sees, so such a list seen from its open side draws nothing (the pole in 0098, a V of two faces). Every
record of an open list that the guest's backface test drops is drawn as well, with its own texture and colours, in its
own OT bucket. Closed lists are unchanged.

## How
- `BackFaces` (`game/render/back_faces.h`) owns both rules: whether a record list is open (its edges, by corner
  position, counted once per list) and drawing a dropped record. A dropped record is rerun through its own emitter
  body over host memory with the backface test off, and its packet goes in as a host packet first in its OT bucket
  (`HostPackets::insertAfter`). Guest RAM, the GTE and the guest's OT stay as the guest left them, as the 0075 sliver
  draw already does; that draw moves onto the same helper.
- Each emitter family's record body takes a sides parameter (front only, or both) instead of a second copy.

## Phases
1. `BackFaces`; A00's object pair `OverlayGt3Gt4` (A00, A07, A0L, A08), which draws the pole. Proof: the pole under the
   bird at report `20261202-142501`'s state.
2. A00's ground `OverlayGroundGt3Gt4`. Proof: the town from the cliff top at report `20261202-140946`'s state, draw
   distance 100: no sea through the town's ground.
3. The `ModelPacket` emitters (`UnlitModelEmitter`, `LitModelEmitter`, `SwayModelEmitter`, `FogModelEmitter`,
   `SubdividedGround`), for the other areas.

Each phase is measured against the one before it (`perf-units`) at its proof state.

---
id: 0143
title: A00 bridge pulleys swing with the deck, and are absent at times
status: resolved
created: 2026-12-22
---

# 0143 — A00 bridge pulleys swing with the deck, and are absent at times

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154343`, `20261218-154402`. Each folder holds the state.

The pulleys at the four deck ends move as the bridge sways, though they stand for something fixed to the cliff.
In the second report, at the near end, the pulleys are not there at all and the guest's flat rope stubs show.
Owner: `BridgeRope` (`game/render/bridge_rope.cpp`). Plan 0080 holds the two chosen rope ends.

Cause: `bridge_rope.cpp:BridgeRope::draw` put the hub on the deck's corner, whose height bobs up to 60 units with the
bridge, and `BridgeRope::nearCliff` compared that height with the ledge: at rest the near deck end (-1940) stands above
its ledge (-1918), so it answered no, and a pulley came and went as the deck swung.

Fix (2026-12-22): the hub is fixed to the cliff at the lip of the drawn ground (`BridgeRope::lipAt`), projected under
the camera alone, and the rope runs from it to the deck's corner. From both reports' states and 0142's: all four pulleys
stand at the cliff edges at rest and while the deck swings, and no flat stub shows. The wheel is still the plain iron
one; the game's own pulley model is plan 0080, step 4.

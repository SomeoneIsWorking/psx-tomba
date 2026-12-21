---
id: 0156
title: A chain in the mine flickers badly
status: resolved
created: 2026-12-22
---

# 0156 — A chain in the mine flickers badly

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-211947`. Each folder holds the state.

At the left edge, a hanging 3D chain loses links between presents: single links and gaps show where a whole chain
should hang. The motion strip marks it.

Cause: `chain_model.cpp:ChainModel::draw` culled each piece by the guest's flat quad, which drops one seen edge-on
(NCLIP magnitude 7 or less), and reported the drop, after which `Chain_drawPieces` (0x80128B08) skips the next piece
too. This chain hangs edge-on to the camera, so retail shows it as broken slivers and the round links went in pairs.

Fix (2026-12-22): a piece is culled by its links' own extent facing the eye (`RoundBars::reaches`), and is never
reported as dropped. From the report's state, presents 20 to 31 (real and in-between) show the chain whole; before,
nearly each showed a different set of links.

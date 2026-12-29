---
id: 0195
title: The mine loses its pulleys' cables, and railing pieces jump in front of enemies
status: resolved
created: 2026-12-29
updated: 2026-12-29
---

# 0195 — The mine loses its pulleys' cables, and railing pieces jump in front of enemies

User, 2026-12-29: in the coal mine objects flicker, gray boxes flicker over the blob enemies, and pulleys hang with no cable. Asked whether
something was left out to save time.

Looked at every entry of A01 with the player's settings (16:9, in-betweens, 3D objects, better fire).

## Pulleys without a cable

Ten of the twelve pulleys of `warp 1/14`'s area have a cable of their own as their third model, and it was never drawn as a solid.
The guest hands that part the ordering table 64 buckets in (cmdListDispatch, cmd + 0x3F), and `RoundBars::submit` took the shifted base's last
slot for the table's start, so its packets were filed under a table nobody walks. Not a saving: a defect of the solid pulleys (0164), whose
look was at the two pulleys without a cable part, which get theirs with the strap.

Fix: `OrderingTable::root()` names the walked table's start whatever base a drawer was handed, `hostSlot()` keeps a host packet inside it, and
every drawer of host packets asks them.

A long cable was also refused whole when its far end left the range the GTE projects. `RoundBars::tube` now cuts a bar there.

Seen in the first build: every pulley at `warp 1/14` has its cable. They came out nearly white, and the pulleys gold where the game's are
copper: the solid pulleys ignored the records' own shading (the cable's goes from 0x55 at the pulley to black) and the drawer's depth cue
(0x80132DC0: toward 0x50 red by SZ / 4; toward black by the distance from the light while the lamp is lit). Both are now in
`PulleyModel` (`RoundBars::cue`, `BarSpan::light`). Seen at `warp 1/14`: cables dark red and pulleys copper, as
the plain objects.

## Gray pieces over the blobs

The walkway's gray railing. Two causes:

- A01's ground, scenery and objects were sorted as retail sorts them, one bucket for a polygon, so a blob crossing the railing went in front of
  and behind its pieces one by one. `AreaDepth` marks A01's draw functions for per-pixel depth, as A00's have been since 0083. The first build
  marked the walker's lamp-lit lists only; the sway and cue lists it draws the walkway with with the lamp off (0x80130838, 0x80130D9C,
  0x8012F8D8, 0x8013000C) are added since.
- Better fire tested the blob's fire its whole half width and 200 view units nearer than the blob, for walls a fire burns against. That is past
  the railing, so the fire was added over it all but the piece the draw order kept in front: a dark gray block in the fire. The slime crawls
  in the open and has a reach of its own (`BetterFire::Reach`, `kCrawling`), measured on chain.state at six shares of the half width: up to
  0.4 the blob's body cuts the fire along straight edges, from 0.8 the fire crosses the railing, 0.6 does neither.

## Looked at

All 33 entries of A01 with the 3D objects and better fire on and off: the same things stand in both, nothing is hidden by the depth marks.
The railing at `warp 1/2` holds through 80 presents of the camera's swing. Entries 22-32 show only the arena fading in or no room at all.

The railing beside the camera at `warp 1/2` that is cut off in one picture and whole in the next is 0193's.

Left as designed: the solid chains are gray iron where the game has cream and blue ones (0164).

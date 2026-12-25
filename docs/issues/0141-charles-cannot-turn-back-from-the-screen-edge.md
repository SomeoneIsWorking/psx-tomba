---
id: 0141
title: Charles cannot turn back from the screen edge
status: resolved
created: 2026-12-16
---

# 0141 — Charles cannot turn back from the screen edge

Found 2026-12-16 while building plan 0064's steps 3-5 (hidden run, town state, base build and new build alike): Charles
runs right until the screen edge holds him (`Charles::holdOnScreen`), stops, and pad 2 left then gives G2 Tomba's push
pose (0xC6) with run speed 0; he does not move or turn until pad 2 right moves him off the edge. From a stand away from
the edge he turns as Tomba does. Repro: town state, both pads right 35 frames, pad 1 released, pad 2 right 34 more, then
pad 2 left (`scratch/coop/startb.py` runs the base build for it).

## Cause

G2 (Charles's copy of Tomba's block) had a wrong wall answer, the byte pair Tomba's run reads for a wall: +0x5F (side
in bit 0, this frame's hit in bit 2) and +0x60 (the terrain probe's hit, from `ActorTomba_settleStep` 0x80054650).

- Nothing cleared it. For G, `FUN_8002288C`, the head of Tomba's frame that the area's per-frame runs, clears +0x60
  and clears +0x5F unless bit 2 is set; G2's step never ran it. Once G2 met a wall (or was seeded from G while Tomba
  touched one), the side stayed: facing that side at a speed of 0xD00 or less gave the push pose 0xC6
  (`FUN_80054E80`), and RunSpeed's wall branch cut every run that way to 0. In the town, after the left wall near x
  3322 he could not run left anywhere again (5F:1, 60:1 for good).
- What held him back was no wall to his run. The repro's stop at town x 5880 is an object's push-out, not the screen
  edge: `CollisionResolve_cylinderResolve` (0x80023D48) moves his node back each frame and writes +0x5F only for a
  type-2 mover (G), and the screen-edge hold likewise moved only his node. G2 kept running at full speed (6912) in
  place, so pad 2 back first waited out Tomba's ten-frame turn skid (pose 0x6E) before he moved.

## Fix (2026-12-16)

- `CharlesBody::step` clears G2's wall answer at its head as `FUN_8002288C` clears G's.
- When his node was put back since G2's last step by no more than his hitbox (an object's push-out, the edge hold),
  `CharlesBody::pushedBack` gives G2 a wall on the side he was put back from along his run (+0x48/+0x4C), as the
  probe writes it (side with bit 2).
- `Charles::holdOnScreen` does the same while his view x stays at an edge without a move (within 1.5 units, the
  error of the whole units the view reads), so standing at the edge he still cannot run out of it.

His run brakes into the block as into a wall and turns the other way at once.

## Proof (2026-12-16, hidden, unpaced, ires 0, fps60, 3840x2160 sink, town state, pad 2 through the virtual gamepad)

- Right screen edge, running into it (both pads left to the wall at x 3322, then pad 2 right to the edge): his run
  brakes at the edge (+0x5F 4); pad 2 left faces him left the first frame and he runs left from the fifth, as the
  rest of his speed brakes out. Before: the same press waited out the ten-frame skid at full speed.
- Left screen edge, Tomba walking away (pad 1 right 160 frames, Charles dragged by the edge with +0x5F 5): pad 2
  right walks him in from the first frame.
- The repro's object at town x 5880: he faces back the first frame of pad 2 left and runs left from the fifth
  (before: skid 0x6E for ten frames). After the left wall, +0x5F and +0x60 clear the frame he leaves it.
- Setting off: presents 60/120/180/240 from the town state are the same in two runs of the new build and in the
  build before it.

Still so: pressed into an edge the camera is moving away from, his run starts and brakes in turn as the edge
recedes; that is Tomba's run against a wall that moves.

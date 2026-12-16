---
id: 0141
title: Charles cannot turn back from the screen edge
status: open
created: 2026-12-16
---

# 0141 — Charles cannot turn back from the screen edge

Found 2026-12-16 while building plan 0064's steps 3-5 (hidden run, town state, base build and new build alike): Charles
runs right until the screen edge holds him (`Charles::holdOnScreen`), stops, and pad 2 left then gives G2 Tomba's push
pose (0xC6) with run speed 0; he does not move or turn until pad 2 right moves him off the edge. From a stand away from
the edge he turns as Tomba does. Repro: town state, both pads right 35 frames, pad 1 released, pad 2 right 34 more, then
pad 2 left (`scratch/coop/startb.py` runs the base build for it).

Cause not traced yet: the hold moves his node back every frame, `CharlesBody::step` then re-seeds G2's position from
the node, and Tomba's walk reads a run that does not advance as a wall.

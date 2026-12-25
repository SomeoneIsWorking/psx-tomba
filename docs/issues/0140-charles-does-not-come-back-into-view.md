---
id: 0140
title: Charles does not come back into view
status: resolved
created: 2026-12-16
---

# 0140 — Charles does not come back into view

User report, 2026-12-16 (Ally, plan 0064): once Charles is outside the camera, nothing brings him back. He must always be
inside the view.

## Cause

The screen-edge hold ran inside his node's step, in the object walk, against the camera the previous frame built: the
camera driver `FUN_8006EC44` runs after the walk. It moved him only along the camera's right axis and only for x; it
gave up when he was behind the eye; and the terrain snap after the move could put him back outside. So he stayed out
when the view moved away from him vertically (Tomba dropping off or climbing a ledge: A00 entry 2, his origin 161 px
above the top of the view for about 30 frames before he fell back in), on a camera re-place or cut, a room swap, a
fast pan, or a wall the terrain kept him behind.

## Fix (2026-12-16)

`Engine::cameraFrame` runs the camera driver for every field frame, the GAME image's area machines included (their
`jal 0x8006EC44` is bound to it), and calls `Charles::afterCamera` after it. There, against the camera the frame
draws, the edge holds him by a step no longer than his hitbox; when it cannot, or his origin is still outside the
draw window (either axis, or in front of the eye), he is put beside Tomba through `placeBeside`.

Checked in a hidden run (A00 entry 2, the ledge drop that lost him before): his origin stays inside the 4:3 window on
every probed frame (topmost 12 px), and when Tomba's drop takes the view away he is beside Tomba the same frame. With
the setting off, presents 60/120/180/240 from the town state and from area 2 entry 0 match origin/main over two runs
of each.

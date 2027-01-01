---
id: 0202
title: The picture wobbles while the camera settles
status: open
created: 2027-01-01
---

# 0202: The picture wobbles while the camera settles

The user's report "wobble" on 2027-01-01 (Ally, b40b8da5+psxport-474bbe8a, 1920x1080, Steady 3D on): in the mine, Tomba sits on the big pipe and the pipe left of
him is marked. The report was filed from the Start menu, so its own clip stands still; its `state.bin` shows it once Start closes the menu.

## Seen (hidden run from the state, the clip of a report, 640x360)

- At rest nothing moves: the camera's words do not change in 3 s. The rest rule of 0200 holds.
- While the camera eases to its place (a second or two after Tomba moves or the menu closes) the near pipe goes back and forth: its left part sits at
  -0.32, -0.16, -0.02, -0.41, -0.22, -0.65, -0.53, -0.83, -0.64, -0.34, -0.60 clip pixels in every second picture, so up to about 1.5 pixels at 1080p.
  The far wall moves far less in the same pictures.

## Likely cause, not yet proven

The eye at `0x1F8000D0` is 16.16, but the view is made from its whole part (`0x1F8000D2/D6/DA`), and its angles are whole 12-bit units. Each tick of the slow
glide rounds both on their own, so what is near hops. 0200 stopped only the last 24 units of that glide.

## Next

Prove it: build the view of the same glide once from the whole eye and once from the 16.16 one, and compare the pipe's places. If so, drawing takes
the fraction with Steady 3D on, while the game's own logic and culling keep the whole words. Spyro 1 had the same with its angles (psx-spyro 0238).

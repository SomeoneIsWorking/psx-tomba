---
id: 0138
title: Charles jumps lower than Tomba and sinks into the ground
status: resolved
created: 2026-12-16
---

# 0138 — Charles jumps lower than Tomba and sinks into the ground

User report, 2026-12-16 (Ally, attract demo with Charles co-op on): Charles can be spawned and
controlled, but he cannot jump as high as Tomba and he sinks a little into the ground.

## Cause and fix (2026-12-16)

- **Jump.** Charles jumped with his scripted freed jump from `FUN_8011C2A0` (launch -0x2800, gravity 0x380), a
  one-off scene hop, not Tomba's. He now jumps as Tomba's airborne step does (`game/player/airborne.cpp`): the launch
  `FUN_80055F48` takes from Tomba's table (0x800A457C by G+0x6D, or the boosted one), gravity 0x360, and the
  `FUN_80056E08` brake when Cross is let go within 10 frames (0x800A4588 by frames held). `Airborne::launchSpeed`,
  `releaseBrake` and `kGravity` are the one source for both.
- **Ground.** He stood with his origin on the floor height. An actor's origin lies +0x84 above its feet: Tomba's growth
  snap keeps G+0x32 + G+0x84 fixed and his ground probe G+0x62 equals it (0x8C); Charles's +0x84 is 0x80 from
  `FUN_8011C52C`. He now stands at the floor less 0x80, and his placements beside Tomba or at an entry take Tomba's
  origin less G+0x62 to his own.

Checked in a hidden run (town state, controller 2 joined): Charles's feet rest on the grass; a held jump rises 479
units for both Tomba and Charles over the same 33 frames, a three-frame tap 255 and 256.

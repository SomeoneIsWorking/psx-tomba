---
id: 0153
title: The doused flame slime turns invisible when Tomba throws it
status: resolved
created: 2026-12-22
---

# 0153 — The doused flame slime turns invisible when Tomba throws it

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-211132`. Each folder holds the state.

The crawling flame slimes (player's correction, 2026-12-22: not the flying pigs): the ice boomerang puts one out, it
turns blue, and Tomba can grab and throw it. It disappears the moment it is thrown. Called very bad by the player.

Reproduced 2026-12-22 by replaying the report's `repro.pad`: held and drawn at pad frame 11520, gone at 11524. The same
with better fire, 3D objects, visual packs, interpolation and perspective off, so no enhancement causes it.

## Cause
`game/player/action_modes.cpp:jumpWithTarget`, the native throw. Retail passes the thrown kind, the return of
`0x8005B134`, to the spawner `0x800537B8` as a third argument (`move a2, v0` at `0x8005BB2C`; the decompiler drops it).
The native call left it out, so the thrown object took kind 0 from a stale register. Its init `0x80068E68` then ran the
animation set-up `0x80077C40`, which the slime's kind skips, and that zeroed the part count `+8`: nothing was
transformed or drawn. Any thrown enemy whose kind is not 0 was set up wrongly.

## Fix
The kind is passed on. The same replay shows the slime spinning with Tomba and tumbling away through pad frame 11536.

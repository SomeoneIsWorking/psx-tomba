---
id: 0153
title: The doused flame slime turns invisible when Tomba throws it
status: investigating
created: 2026-12-22
---

# 0153 — The doused flame slime turns invisible when Tomba throws it

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-211132`. Each folder holds the state.

The crawling flame slimes (player's correction, 2026-12-22: not the flying pigs): the ice boomerang puts one out, it
turns blue, and Tomba can grab and throw it. It disappears the moment it is thrown. Called very bad by the player.

Reproduced 2026-12-22 by replaying the report's `repro.pad`: held and drawn at pad frame 11520, gone at 11524. The same
with better fire, 3D objects, visual packs, interpolation and perspective off, so no enhancement causes it.

---
id: 0163
title: Better fire on the flying pigs and their fireballs
status: done
created: 2026-12-22
---

# 0163 — Better fire on the flying pigs and their fireballs

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-210633`, `20261220-210651`. Each folder holds the state.

Two flames better fire (0077) leaves alone: the one a flying pig carries, and the trail of the fireball it drops.

Done 2026-12-22: both are objects A01's `0x8012E868` draws as animated quads (updates `0x80133D74`, `0x80133958`);
`FxSpriteAnchored` draws that emitter natively and `BetterFire` burns them as plumes. Seen from both reports' states over
twelve consecutive presents each: the carried flame burns behind the pig, the breath flows down as fire that grows and
fades, and it moves on every present.

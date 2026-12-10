---
id: 0132
title: the chicks should drop on the first hit but they did in the second
status: resolved
created: 2026-12-08
resolved: 2026-12-10
---

# 0132 — the chicks should drop on the first hit but they did in the second

User, 2026-12-08: the chicks should drop on the first hit, but they dropped on the second. Again 2026-12-10, Ally:
the chicks still take two hits to drop. Session: `scratch/crash-ally-1208/pad_session.pad` in the main checkout.

The chicks are the ones a seesaw egg hatches onto a water pump's top ("Chick from an Egg"). Striking the pump's drum
with the blackjack spawns the chick on it (FUN_80127384, handler FUN_80126264), and the chick's state 1 drops it
through FUN_80127420, which arms a 20-frame countdown once the pump's `+0x5E` byte is clear.

## Cause and fix

The native FUN_80127420 (`game/ai/beh_toy_spawn_family.cpp`) armed the countdown when `+0x5E` was set, the guest's
`bnez` inverted: the chick sat on the pump until a second strike left the byte set. It now arms on a clear byte and
returns the guest's v0 (1 armed, else the 20 from the delay slot). The same check against tomba2-decomp's A00
assembly found FUN_8012763C's first call fed a stale a0; the guest passes 0x4D.

Shown on the session's replay, twice with the same result: the first strike (pad f1152) spawns the chick at f1170,
it arms at f1171 and falls at f1178 (before: armed only at f1346, after the second strike at f1339). Crop:
`scratch/t2play/0132-first-hit-drops-chick.png` in the main checkout (f1150 to f1240).

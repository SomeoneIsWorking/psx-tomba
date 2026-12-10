---
id: 0120
title: Pig vanishes when the water pump is hit
status: resolved
created: 2026-12-06
---

# 0120 — Pig vanishes when the water pump is hit

User report on the Ally, 2026-12-06 (the pig is gone; the user: the pig vanishes when the water
pump is hit), `~/.config/tomba2/bug-reports/20261206-111431-what-happened-to-the-pig/` on the Ally (state.bin, repro.pad,
build be5dae86+psxport-123454a3).

In A00 a pig rides the water pump's barrel. After Tomba hits the pump the barrel tips and the pig is gone. The GPU
device render of the reported frame (`psx.png`) lacks the pig too, so the guest never drew it: the defect is in guest
state or a native owner of it, not in the record renderer. Whether retail throws the pig somewhere visible (the pool
on the right already holds one) is the first thing to establish from the decomp.

## Cause and fix (2026-12-06)

Not retail: the pig vanishes only with the "Swim in the open sea" mod on (`PSXPORT_TOMBA2_SEA_SWIM`, in the user's
settings). Replaying `repro.pad` on HEAD with the user's settings reproduces it; with the mod off the pig is thrown
out of the barrel along the path and lands beside Tomba.

The pig (node 0x800FD328, handler FUN_80145230) is initialised before its position is set. Its snap
(`Collision_snapObjectToTerrain` → `Collision_sectorProject` 0x80047778) finds no sector on `node+0x2A` and calls
`Collision_sectorFind` 0x800490E4, which takes the first run whose box, widened by 128, holds the probe (0, 0), else
sector 1. Retail has no run there, so the pig gets sector 1. `SeaSector`'s second run (sector 52, along x 0 from z 0)
held the origin, so the pig got sector 52 (store watch: `[800FD352]=0x34` from ra 0x800477BC). Riding the barrel it
never snaps; the pump's throw (FUN_80140AF4 → FUN_801406E4) snaps it onto sector 52: x 0, heading 0xC00 along z,
off any ground, so it falls to y 16 and despawns (FUN_80145230 state 3). The natives on the path
(`ActorZonedAttacker::idleTick` and `typeInit`, `AssemblyRider`, `NodeXform::propagateParts`) match the guest
under `PSXPORT_OVERRIDE_DIFF` over the hit, memory for memory (`scratch/i0120/t4/run.log`).

Fix at the owner, `SeaSector`: sector 52 starts at z 192, the first cell edge outside the find's 128 margin of the
origin, so an unplaced actor falls back to sector 1 as in retail (plan 0068).

Shown with the user's settings, replay `repro.pad`: the pig keeps sector 1, flies out along the path and lands at
x 5441 (`scratch/i0120/t7.out`); before and after at pad frames 1599, 1620 and 1660 in
`scratch/i0120/ev/before_after.png`. At pad frames 1440, 1599, 1620 and 1660 the fixed build with the mod on is byte
for byte the same picture as with it off (the retail table), three runs on and one off all equal; the build before the
fix, three runs equal to each other, differed in the pig and in two hanging signs in the town's background
(`scratch/i0120/ev/masks.png`), other actors placed the same way.

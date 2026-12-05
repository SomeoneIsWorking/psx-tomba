---
id: 0084
title: Objects in view are unloaded
status: resolved
created: 2026-12-01
---

# 0084 — Objects in view are unloaded

Status: fixed 2026-12-01 for the reported screen (reported 2026-11-29, Ally). Owners: `game/render/cull.cpp` `Cull::farLimit`, `game/ai/assembly_view_gate.cpp`.

## Reported
"I'm not sure if we should change this but the objects here are unloaded like this, I think we should" (the
summary ends there). User, 2026-12-01, how it ends: "I think we should change it so they are always loaded
when in view. This also applies to some other things but not everything otherwise for example the initial area keeps
loaded even when near the end because it is technically in view but it is also very far away" — marked x 12–42 %, y 4–44 %, the upper cliffs past the rope bridge. Report
`~/.config/tomba2/bug-reports/20261129-104054-i-m-not-sure-if-we-should-change-this-but-the-ob` (copied from the Ally; pad frame 20873).

## Cause
The marked cliffs hold the bucket-and-beam assemblies of FUN_8012EB54 (placement records 13-24). Their visibility gate
FUN_80130AC4 shows them only while Tomba's collision sector (`0x800E7EAA`) is in a fixed range; at the report Tomba
is in sector 1, so they are hidden with no view test, though in view at 6500-8000 units. Separately the object cull's
far limit (6145 for that class) drops a chest past the waterfall.

## Fix
`AssemblyViewGate` owns FUN_80130AC4 and runs the gate's own part culls (FUN_80077A4C) where retail hides the
assembly by sector, so it shows when in view and within the draw distance; the Draw Distance setting grows the far
limits. At the report's state both the assemblies and the chest draw (`scratch/repro/c0084fix/cmp.png`). Other A00 sector
gates (about thirty sites read the sector byte) still hide their objects by sector; each changes when a screen shows it.

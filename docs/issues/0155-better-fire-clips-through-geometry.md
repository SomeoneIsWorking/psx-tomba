---
id: 0155
title: Better fire sometimes shows through geometry
status: resolved
created: 2026-12-22
---

# 0155 — Better fire sometimes shows through geometry

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-211749`. Each folder holds the state.

On the pipe by the bottle, a flame is cut by or drawn through the surface it stands behind; it happens rarely.
See 0139 for the layering of the flame packets.

## Resolved 2026-12-22

The flame by the bottle burns behind the wall and the original hides it (`scratch/fire22/mz.jpg`, bottom row).
psxport's `orderEntries` (`record_entry_order.cpp`) moves a fire after the last later polygon that writes depth over its
bounds. Here that is the bottle, so the fire jumped over the wall between them, which A01's scenery emitter
(`0x8013000C`) draws nearer (view depth 2660-2820 against 4456) without writing depth: nothing was left to hide it. It is
rare because it takes a depth writer in front of such a wall. The search now ends at an opaque polygon that writes no
depth and lies wholly nearer than the fire.

Shown at the report's state: the flame is gone from the wall on presents 20, 25 and 31, as with better fire off, and the
slime's own fire is still drawn (`mz.jpg`: before, after, off). A wall that only partly lies nearer still leaves the fire
where it was moved to; no report shows that case.

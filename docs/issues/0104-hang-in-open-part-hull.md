---
id: 0104
title: Hang in the open-part hull
status: resolved
created: 2026-12-03
---

# 0104 — Hang in the open-part hull

User, 2026-12-03, Ally: "Tomba 2 crashed on ally, check if there are logs".

Status: fixed (2026-12-03). Owner: `game/render/open_parts.cpp` (`OpenParts::hullKind`).

## Evidence
`~/.local/state/psxport/tomba2_port/last-run.log` on the Ally ends at frame 9958 (12:35:04Z), right after a stage step
(`sm 4e` 0 → 1). The journal has the watchdog's `STUCK: no frame presented within the timeout` at 15:35:07 local, guest
pc 0x8003C048, ra 0x801464AC, with the host stack in `OpenParts::hullKind` ← `classify` ← `OverlayGt3Gt4::closePart` ←
`emitGt4` ← `submitBlock` (A00's model walker).

## Cause
`OpenParts::hullKind` (plan 0072, issue 0098) finds hull planes by trying every triple of a part's distinct corners
against every corner: O(points⁴). A large open part stalls the frame past the watchdog.

## Reproduction
The session's pad recording (`pad_session.pad`, its card's sha256 matching) replays from boot but drifts: its
transitions land hundreds of frames off the session's (9237 against 8735), so neither build reaches the hung frame.
Timing `hullKind` over 300 frames of six area-0 report states instead: the largest open part, 119 faces and 86 corners,
took 12 ms. At the fourth power of the corner count, a part of a few hundred corners takes seconds.

## Fix
A part is convex when each face's own plane has every corner on one side; the first face that fails ends the test.
The missing hull planes are sought only through the part's open edges, each with every corner as its third point.
Cost: faces × corners plus open edges × corners². Over the same six states, the 86-corner part takes 27 µs, and the
359 classifications and the bird state's caps per part are the same as before (`scratch/i0104/hull/`, `caps/`).

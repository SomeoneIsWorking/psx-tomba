# 0104 — Hang in the open-part hull

User, 2026-12-03, Ally: "Tomba 2 crashed on ally, check if there are logs".

Status: open.

## Evidence
`~/.local/state/psxport/tomba2_port/last-run.log` on the Ally ends at frame 9958 (12:35:04Z), right after a stage step
(`sm 4e` 0 → 1). The journal has the watchdog's `STUCK: no frame presented within the timeout` at 15:35:07 local, guest
pc 0x8003C048, ra 0x801464AC, with the host stack in `OpenParts::hullKind` ← `classify` ← `OverlayGt3Gt4::closePart` ←
`emitGt4` ← `submitBlock` (A00's model walker).

## Cause
`OpenParts::hullKind` (plan 0072, issue 0098) finds hull planes by trying every triple of a part's distinct corners
against every corner: O(points⁴). A large open part stalls the frame past the watchdog.

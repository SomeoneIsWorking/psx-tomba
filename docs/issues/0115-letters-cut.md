---
id: 0115
title: Letters cut
status: open
created: 2026-12-05
---

# 0115 — Letters cut

User, 2026-11-20, Fedora (feedback report `20261120-201501-some-letters-have-these-cuts`, Tomba!): "Some letters have these cuts"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261120-201501-some-letters-have-these-cuts` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: open: the reported D is whole on HEAD; the t still shows notches. Owner: psxport `runtime/psx/present/outline_text.cpp` (glyph fields).

## Check on HEAD (2026-12-05)

The marked letter is the D of "MEMORY CARD slot 1" on the Save screen's slot page; in the report its lower left corner
is cut where the shadow meets the stem. Reached from a New Game state at the village sign (`spot 0 0 1 4330 -1052
3968`, up + circle on the sign, OK on "Save?"), 16:9 at 4K: the D, and every other capital on the page, draws whole in
the typeset outline font (plan 0067) (`scratch/fan/p115/e_zoom.png`).

Still there: the lowercase t of "slot" has small dark nicks where its crossbar meets the stem
(`scratch/fan/p115/t_zoom.png`). Fredoka's t is two overlapping contours; the multi-channel field keeps a channel
disagreement at their crossing that the nonzero sign pass does not clear. The fix is in the field generation (merge
overlapping contours before the field is built), a psxport change.

## Transcripts (2026-12-05)

No user word on this report after 2026-11-20. The 2026-12-05 fan-out agent left the t's nicks open for a psxport
outline-field change; no such change has landed.

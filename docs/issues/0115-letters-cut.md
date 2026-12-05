---
id: 0115
title: Letters cut
status: resolved
created: 2026-12-05
---

# 0115 — Letters cut

User, 2026-11-20, Fedora (feedback report `20261120-201501-some-letters-have-these-cuts`, Tomba!): some letters are cut

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261120-201501-some-letters-have-these-cuts` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (2026-12-06). Owner: psxport `runtime/psx/present/outline_text.cpp` `colourEdges` (psxport facd475c).

## Check on HEAD (2026-12-05)

The marked letter is the D of "MEMORY CARD slot 1" on the Save screen's slot page; in the report its lower left corner
is cut where the shadow meets the stem. Reached from a New Game state at the village sign (`spot 0 0 1 4330 -1052
3968`, up + circle on the sign, OK on "Save?"), 16:9 at 4K: the D, and every other capital on the page, draws whole in
the typeset outline font (plan 0067) (`scratch/fan/p115/e_zoom.png`).

Still there: the lowercase t of "slot" has small dark nicks where its crossbar meets the stem
(`scratch/fan/p115/t_zoom.png`). Fredoka's t is two overlapping contours; the multi-channel field keeps a channel
disagreement at their crossing that the nonzero sign pass does not clear. The fix is in the field generation (merge
overlapping contours before the field is built), a psxport change.

## Fix (2026-12-06)

Cause: `FieldGenerator::draw` coloured edges with msdfgen's `edgeColoringSimple`, which gives a contour without corners
one two-channel colour. Fredoka is rounded, so the t's stem and crossbar (and the 1's flag and stem) are smooth
contours that overlap. Where they cross, msdfgen's `OverlappingContourCombiner` takes one contour's distance per
texel, whose third channel no edge of that contour sets, and neighbouring texels taking the other contour swap which
channel is unset; the sampled median then draws an X at the crossing. `colourEdges` colours every smooth contour white:
msdfgen's colouring rule constrains only the edges meeting at a corner, and a smooth contour needs no corner channels,
so white gives each texel all three channels from whichever contour it takes.

Shown on the Ally, ires 0, fps60, 3840x2160, the Save screen's slot page reached from a New Game boot (`spot 0 0 1
4330 -1052 3968`, up + circle on the sign, Yes): the same binary with `edgeColoringSimple` draws the X in the t and a
notch in the 1 of "slot 1"; with `colourEdges` both are whole, and the D and every capital are whole in both
(`.lanes/text/psx-tomba/scratch/text/p115.png`: the report, without, with; `p115_t.png` the t and 1 zoomed). Spyro 2's Summer Forest pause at the same settings: the fix turns the
three shadow-coloured pixels inside the t of "Options" and "Quit Game" to the letter's colour and changes nothing
else in its text (`sp_px.png`).

## Transcripts (2026-12-05)

No user word on this report after 2026-11-20. The 2026-12-05 fan-out agent left the t's nicks open for a psxport
outline-field change; no such change has landed.

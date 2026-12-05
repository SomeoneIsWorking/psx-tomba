---
id: 0111
title: Flicker
status: resolved
created: 2026-12-05
---

# 0111 — Flicker

User, 2026-11-12, Fedora (feedback report `20261112-082705-flicker`, Tomba!): flickering

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261112-082705-flicker` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed by issue 0041 (shown on HEAD 2026-12-05). Owner: `game/core/frame/frame_driver.cpp` (`FrameDriver::stepFrame`).

## Cause and fix

The report is pad frame 45, the opening movie in the selector. Committing the record each turn while a movie
presented put a black frame between movie frames; while `Fmv::presenting()` the frame driver now rotates the fence
with `commitUnpresented`, so the movie's frames are the only presents (issue 0041, which cites this report).

## Check on HEAD (2026-12-05)

The report's motion strip alternates black and movie presents (0, 84, 0, 71, 0, 59 ... mean luminance). The selector
no longer plays the movie (it is static); the opening's movies play after the pick. From boot, unpaced at 16:9 with
`PSXPORT_DEBUG=presentseq` (`scratch/fan/p111/run4.log`): LOGO.STR's 255 video frames get 255 presents and OP.STR's
2026 presents are one per fence, with no frame-driver present between them; presents taken during OP.STR show
consecutive movie frames, none black (`scratch/fan/p111/op_sheet.png`).

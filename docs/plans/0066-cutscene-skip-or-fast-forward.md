---
id: 0066
title: Skip a cutscene, or hold a button to speed it up
status: done
created: 2026-12-01
---

# 0066 — Skip a cutscene, or hold a button to speed it up

Asked 2026-11-27 (Fedora), feedback report `~/.config/tomba2/bug-reports/20261127-125004-not-a-bug-but-i-was-just-going-to-ask-for-a-cuts`
(pad frame 4768): "Not a bug but I was just going to ask for a cutscene skip or a button to hold to make it go
faster".

Status: built 2026-12-01 (hold to speed up); on Square with real-time audio 2026-12-03.

## Design
Holding Square (the pad's X; bit 0x8000 of the pad sample `0x800ECF54`) while a cutscene holds the letterbox open
(`0x1F800137` = 1) runs the scene faster. It is not the confirm button, which the dialog takes as its own.

- The frame driver runs `CutsceneFastForward::kPasses` (4) passes of FUN_80050B08 per frame instead of 1. Only the
  first pass is audible (`PassRole::audible`): `Engine::frameUpdate` ticks libsnd's sequencer and advances the SPU
  for its fields; the other passes run only libsnd's user callback per field, which moves the dwell counter the
  frame gate reads. Music and sounds keep real time while the scene runs faster.
- A pass shows the buffer the pass before drew, so only the last two passes send their ordering table to the GPU;
  the others still build it, upload to VRAM and swap. The record that follows is a declared cut (`FrameCut`), so no
  in-between blends across the skipped passes.
- A dialog box typing or showing a finished page (`FUN_8007D594` states 1 and 2) gets the confirm edge for its
  own call: the line completes, then the page turns with its sound, as taps would do. Nothing else sees that edge.
- Releasing the button, or the letterbox closing, returns to one pass per frame.

A skip that jumps past a cutscene is not built. The scripts set story flags and items as they run, so jumping to
the end would need each scene's own terminal. Holding the button runs every step of the script instead, so the
report's cutscene (`scratch/repro/p0066/h60_sheet.png`) ends in about 80 frames instead of about 240 with taps.

## Not yet checked
A yes/no question inside a cutscene; audio while held in a paced run with sound.

## User direction (2026-12-03)

User, 2026-12-03 (device not named): "Speeding up a cutscene shouldn't affect music imo and since B is both confirm
and speedup, I think we can move the speedup to X".

So: the speed-up is held on its own button, the layout's X (not the confirm button), and the music plays at its
normal speed while scenes run faster.

Built (2026-12-03): from the new game's opening cutscene, a run holding Square writes the same audio per presented
frame as one not holding it (5.9 KB, two fields), their first 15 s are sample-identical, and the held run reaches
the scene's later sounds and music sooner (`scratch/i0066/`).

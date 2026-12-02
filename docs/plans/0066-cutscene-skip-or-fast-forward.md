# 0066 — Skip a cutscene, or hold a button to speed it up

Asked 2026-11-27 (Fedora), feedback report `~/.config/tomba2/bug-reports/20261127-125004-not-a-bug-but-i-was-just-going-to-ask-for-a-cuts`
(pad frame 4768): "Not a bug but I was just going to ask for a cutscene skip or a button to hold to make it go
faster".

Status: built 2026-12-01 (hold to speed up).

## Design
Holding the dialog's own confirm button (the layout's confirm bit `0x1F800174`, Circle by default, read from the
pad sample `0x800ECF54`) while a cutscene holds the letterbox open (`0x1F800137` = 1) runs the scene faster. The
game takes a confirm press only as an edge, so holding it does nothing in retail.

- The frame driver runs `CutsceneFastForward::kPasses` (4) passes of FUN_80050B08 per frame instead of 1. Every pass
  runs the guest's whole frame, music and sounds included; the audio queue drops what it cannot play.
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
A yes/no question inside a cutscene, and audio while held, in a paced run with sound.

## User direction (2026-12-03)

User, 2026-12-03 (device not named): "Speeding up a cutscene shouldn't affect music imo and since B is both confirm
and speedup, I think we can move the speedup to X".

So: the speed-up is held on its own button, the layout's X (not the confirm button), and the music plays at its
normal speed while scenes run faster.

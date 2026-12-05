---
id: 0114
title: Prompt graphics issues
status: resolved
created: 2026-12-05
---

# 0114 — Prompt graphics issues

User, 2026-11-20, Fedora (feedback report `20261120-200605-prompt-graphics-issues`, Tomba!): prompt graphics are wrong

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261120-200605-prompt-graphics-issues` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed; the dark icon is retail (2026-12-06).

## Check on HEAD (2026-12-05)

The marked box holds the prompt bar's button glyph and the weapon icon under the bar. The report's state is format
1; its RAM puts Tomba at the village sign (area 0, sector 1, (10354, -1012, 3968)), reached with `spot`.

- The glyph: in the report it was the striped "L" keycap the outline atlas drew then. HEAD draws the player's glyph
  cleanly (the keyboard's L keycap, or the pad's B), `scratch/fan/p114/crop.png`.
- The black shape with a "+": the HUD's weapon icon (the item strip, centred on column 160 at y 0xD4) sits under the
  bar's lower half, and the bar's subtractive backdrop darkens the icon's navy to black. Beetle's device render of the
  same frame at 4:3 (`renderpath device`) has the same black pixels (000000) there (`scratch/fan/p114/devcrop.png`),
  so retail draws it too.

Checked again 2026-12-06 on the Ally (ires 0, fps60, 3840x2160, `spot 0 0 1 10354 -1012 3968` from a New Game boot):
the pad's B and, after a keyboard key, the L keycap draw cleanly in the outline font beside the report's striped
keycap (`.lanes/text/psx-tomba/scratch/text/p114.png`). The icon darkened under the bar is the retail picture; hiding
the item strip under a prompt bar would be a change from retail, which the user has not asked for.

## Transcripts (2026-12-05)

The user has not answered the item-strip question; the transcripts hold nothing more on this report.

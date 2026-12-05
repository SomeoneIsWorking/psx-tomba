---
id: 0067
title: A better menu font
status: done
created: 2026-12-01
---

# 0067 — A better menu font

Reported 2026-11-29 (Ally), feedback report `~/.config/tomba2/bug-reports/20261129-103852-not-a-bug-just-this-font-is-ugly`
(pad frame 18624), marked x 13–30 %, y 11–17 % of the pause menu's Items page: "not a bug, just, this font is ugly".
User, 2026-12-01: feedback like this is work to start, not an idea.

Status: built 2026-12-01.

## Cause
Each letter's outline was fitted to its own bitmap glyph's ink box in a thin face (Fira Sans Regular): letters of one
word differed in size and baseline, the narrow lowercase left wide gaps in the game's 8-texel cells, and the thin
strokes sat under a full-texel shadow.

## Design
The letter fonts (8x16 and 8x8) are typeset (psxport plan 0207, `OutlineFont::typeset`): Fredoka at weight 600 and its
widest (`wdth` 125), one size per font with its capitals as tall as the bitmap's, every letter on the bitmap's
baseline, its advance centred in the cell. A letter too wide for its cell (m, w) comes from a narrower Fredoka
instance rather than a squeeze; a descender too deep for the cell (the 8x8 font's g, p, q, y, whose baseline sits on
the shadow row) is shortened. Layout, colours and the shadow stay the game's.

## Check
The report's Items page (state load, present ≥ 20) and a dialog box (report `20261127-125004-…`, present 45), at 4K.

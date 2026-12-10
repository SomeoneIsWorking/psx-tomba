---
id: 0125
title: Subscreen prompt keycaps differ in colour and the white ones sit on parchment
status: resolved
created: 2026-12-06
---

# 0125 — Subscreen prompt keycaps differ in colour and the white ones sit on parchment

User, 2026-12-06, looking at the subscreen Items tab header K Equip, J Note, L Menu, I Close in a hidden keyboard
run: a minor oddity: J is pink while the others are white, and white sits on a light background.

## Cause

A prompt button drawn from the player's glyph set (`OutlineGlyph::padArt`) took the CLUT index most of its retail
bitmap's ink held. Each retail button ring has its own index (the square's is the pink one), so under a keyboard, a
Nintendo pad or an Xbox pad without a face colour the keycaps were filled in whatever each ring's colour is in the
row's CLUT: pink for the square, near-white for the others, none of it the row's text colour.

## Fix

`OutlineFont::buttonInk` names the one CLUT index every padArt glyph takes (psxport `outline_text.cpp`); Tomba 2's text
fonts set it to the icon font's mid grey (index 4 of its grey ramp), which reads on the parchment header and on the
dark panels alike. The white (index 2) and light grey (3) ramps vanish into the parchment. Xbox faces keep their
colour discs; PlayStation pads keep the retail art.

## A prompt that changes mid-run (pit's 0122 run, `on-respawn.png`)

The hint showed the retail PS circle at present 80 and an Xbox red B from present 96 with no input change. Not a second
switch of the glyph set: a glyph draws its retail bitmap until its outline field lands at a later sealed frame
(`outline_text.cpp`), and the set was already Xbox, because a pad verb's injected gamepad opening names the family
(`HostInput` `noteGamepad` on open; `[input] button prompts show the xbox glyphs` at the open, seen in this lane's
runs). The family changes only on a device's first press or open, never between those.

The retail bitmap's flash is fixed too (psxport 7d8ab3a5): until a pad glyph's outline lands, the atlas holds an empty
field for it, so an Xbox or keyboard player sees a blank for the first present of a prompt, never the PS ring. The
subscreen header's first presents, `scratch/glyph/first-presents.png` (before: PS cross, square, circle, triangle at
the first header present; after: blank, then the Xbox discs).

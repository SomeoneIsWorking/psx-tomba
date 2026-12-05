---
id: 0100
title: Prompt text too bold
status: resolved
created: 2026-12-03
---

# 0100 — Prompt text too bold

User, 2026-12-03, Fedora (looking at the hut's "Use ↑ + B to talk" prompt bar, shown in the 0096 proof): "Also imo
that text is way too bold".

## Fixed

The letter fonts were Fredoka at `wght` 600 (`game/ui/text_fonts.h:font`). They are now Regular (400); the hut prompt
bar's letters are visibly lighter with the shadow unchanged. The title labels (Sniglet ExtraBold) are untouched.

## User follow-up (2026-12-03)

User, 2026-12-03 (device not named): "I said prompt text is too bold? I think I said it for HP, I don't remember
saying prompt text is too bold, maybe I did idk". The text meant is most likely the HP gauge's digit (vector HP, plan
0070), which was in the same proof picture. The digit is to be made lighter; the prompt bar's Regular weight stays
unless the user asks it back.

## Fixed (HP digit, 2026-12-03)

The gauge's digit is lettered in Fredoka Medium (500) instead of Sniglet ExtraBold (`game/ui/text_fonts.h:digitFont`).
From the 0099 report's state the "3" is visibly lighter, with its rim and fill unchanged (`scratch/i0100/hp/cmp.png`:
the report's screen left, this build right).

## Resolution

25cb2cda (letter fonts Fredoka Regular) and a9e84db0 (HP digit Fredoka Medium, the text the user meant).

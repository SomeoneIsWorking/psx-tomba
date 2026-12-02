# 0100 — Prompt text too bold

User, 2026-12-03, Fedora (looking at the hut's "Use ↑ + B to talk" prompt bar, shown in the 0096 proof): that text
is also far too bold.

## Fixed

The letter fonts were Fredoka at `wght` 600 (`game/ui/text_fonts.h:font`). They are now Regular (400); the hut prompt
bar's letters are visibly lighter with the shadow unchanged. The title labels (Sniglet ExtraBold) are untouched.

## User follow-up (2026-12-03)

User, 2026-12-03 (device not named): the bold remark was probably about the HP display, not the
prompt text, though that is uncertain. The text meant is most likely the HP gauge's digit (vector HP, plan
0070), which was in the same proof picture. The digit is to be made lighter; the prompt bar's Regular weight stays
unless the user asks it back.

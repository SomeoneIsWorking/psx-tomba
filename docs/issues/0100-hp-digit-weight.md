# 0100 — Prompt text too bold

User, 2026-12-03, Fedora (looking at the hut's "[quote removed]" prompt bar, shown in the 0096 proof): "[quote removed]"
.

## Fixed

The letter fonts were Fredoka at `wght` 600 (`game/ui/text_fonts.h:font`). They are now Regular (400); the hut prompt
bar's letters are visibly lighter with the shadow unchanged. The title labels (Sniglet ExtraBold) are untouched.

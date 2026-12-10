---
id: 0094
title: PlayStation button prompts in the save and triangle menus
status: resolved
created: 2026-12-02
---

# 0094 — PlayStation button prompts in the save and triangle menus

User, 2026-12-02, Ally (report `20261202-141941`, pad frame 20563): button prompts here and in the triangle menu are
not replaced.

Marked: the ✕:OK prompt on the save screen; the triangle (item) menu shows the same PlayStation glyphs. Expected: the
player's pad glyphs, as elsewhere.

## Cause and fix

`game/ui/ui_sprite_compose.cpp:UiSprite::compose` draws both menus' prompt bars from sprite definitions whose pieces
sample the 16x16 icon cells on the font page (960, 256), but only DialogGlyphs named its packets as icon glyphs, so the
outline atlas never took these. Compose now names each piece that samples an icon glyph (`text_fonts::iconGlyphAt`).
Shown on the report's state under a virtual Xbox pad: the save screen and the Items menu draw A, X, B and Y.

## Resolution

a16029db: `UiSprite::compose` names each piece that samples an icon glyph, so the outline atlas draws the player's pad glyphs.

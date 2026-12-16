---
id: 0080
title: Rope openings in the cliff faces (A00 bridge)
status: planned
created: 2026-12-16
---

# 0080 — Rope openings in the cliff faces (A00 bridge)

User, 2026-12-16 (Fedora), after issue 0142 and the pulley at the deck end: "a much better solution would be to
create openings on the cliff sides where ropes go into, a bridge with chains on the mines level has this, we should
plan this imo". The pulley at the deck end (issue 0142) stays until this lands.

## Reference

The mines level's chain bridge already does this in retail art: its chains run into openings in the rock. Find that
area and the draw of its openings (tomba2-decomp notes, `warp` to it), and read how the opening is made: a model, a
textured quad with a dark interior, or part of the ground mesh. The A00 openings follow that look, not an invented one.

User, same day, on the invented iron pulley: "the game has its own pulleys you didn't need to invent new ones". Where a
rope still needs a wheel, it is the game's own pulley model (the wheels the user pointed out by the chains), found by RE
and drawn with its own art, never a new one.

## Steps

1. RE the mines bridge's openings: area, owner, art (page, CLUT, cells) and how they sit on the face. Note it in
   tomba2-decomp.
2. Place: each A00 rope's deck end lies on its cliff (`BridgeRope`, `kDeck`); the opening is centred on the deck end,
   facing along the rope toward the deck, on the face found from `GroundSurface` the way `BridgeRope::nearCliff` finds
   it, so it sits on proven ground.
3. Draw under `ModSettings::solidObjects`: the opening with the mines' art (or its look rebuilt natively if the art
   cannot be shared across overlays), depth-tested at `BridgeRope::kSite`, and the deck rope continuing a short way
   into it so its end is hidden inside.
4. Remove the invented pulley (issue 0142's stop-gap) once the openings show; any wheel kept is the game's own.
5. Show: near and far bridge ends at A00, off byte-identical to retail's strip, two runs each.

---
id: 0080
title: Rope openings in the cliff faces (A00 bridge)
status: in-progress
created: 2026-12-16
---

# 0080 — Rope openings in the cliff faces (A00 bridge)

User, 2026-12-16 (Fedora), after issue 0142 and the pulley at the deck end: "a much better solution would be to
create openings on the cliff sides where ropes go into, a bridge with chains on the mines level has this, we should
plan this imo". Then: "I wanna keep both pulleys and cliff-openings works separately to switch when I want to, not as
a setting but I'll tell you to swap them". So both stay in the code as two ends for the rope, one chosen in code
(one constant in `BridgeRope`), and an agent swaps them when the user asks; neither is a player setting.

## Reference

The mines level's chain bridge already does this in retail art: its chains run into openings in the rock. Find that
area and the draw of its openings (tomba2-decomp notes, `warp` to it), and read how the opening is made: a model, a
textured quad with a dark interior, or part of the ground mesh. The A00 openings follow that look, not an invented one.

User, same day, on the invented iron pulley: "the game has its own pulleys you didn't need to invent new ones". The
pulley end becomes the game's own pulley model (the wheels the user pointed out by the chains), found by RE and drawn
with its own art, replacing the invented wheel.

## Steps

1. RE the mines bridge's openings: area, owner, art (page, CLUT, cells) and how they sit on the face. Note it in
   tomba2-decomp.
2. Place: the deck ends bob with the bridge (issue 0143), so the opening is fixed to the cliff at the lip
   `BridgeRope::lipAt` finds from the drawn ground, facing the deck, where the pulley stands now.
3. Draw under `ModSettings::solidObjects`: the opening with the mines' art (or its look rebuilt natively if the art
   cannot be shared across overlays), depth-tested at `BridgeRope::kSite`, and the deck rope continuing a short way
   into it so its end is hidden inside.
4. The pulley end: replace the invented wheel with the game's own pulley model at the same place (level with the
   cliff's lip, against the face). Done 2026-12-22: the wheel is the bridge crank's own, with the rope wound over it
   (`BridgeRope::woundRope`); seen at both ends of the bridge.
5. One constant in `BridgeRope` picks the opening end or the pulley end; each end's code is its own function, and the
   one not picked still builds. Ship with the one the user last asked for.
6. Show each end: near and far bridge ends at A00, off byte-identical to retail's strip, two runs each.

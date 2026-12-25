---
id: 0142
title: A00 bridge pulleys sit below the deck and the rope flickers
status: resolved
created: 2026-12-16
---

# 0142 — A00 bridge pulleys sit below the deck and the rope flickers

User report 2026-12-16 (build ce4eae09, `~/.config/tomba2/bug-reports/20261216-180737-…`, state and pad repro in the
folder): "rope flicker but you can remove this part of the rope, also the pulley is lower than the bridge which makes
it look wrong as in it makes no sense, also should be 3d ropes".

On screen at the near cliff (`BridgeRope`, `game/render/bridge_rope.cpp`, plan 0071 "Pulleys"): the pulley hangs on
the cliff face below the deck's end, and the guest's flat rope strip runs from the deck end up the cliff past it.

To do, at the owner:
- Drop the rope stretch from the deck end to the anchor (the part that flickers); the deck ropes end at a fitting at
  the cliff edge level with or above the deck, never below it.
- The deck's own side ropes are still the guest's flat textured strips: draw them as round 3D ropes
  (`RoundBars::path`, as the stretch to the pulley is now).

Fixed 2026-12-16: the rope stretch up the cliff is gone; the pulley's hub is the deck end, where the deck's rope stops,
on a level bracket into the cliff (`BridgeRope::mountFor`). Checked from the report's state
(`scratch/pulley2/on/crop.png`). Openings in the cliff for the ropes are plan 0080 (user: "next week").

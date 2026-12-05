---
id: 0110
title: Objects culled too soon
status: resolved
created: 2026-12-05
---

# 0110 — Objects culled too soon

User, 2026-11-12, Fedora (feedback report `20261112-082541-objects-get-culled-too-soon`, Tomba!): "Objects get culled too soon"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261112-082541-objects-get-culled-too-soon` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (checked 2026-12-05). Owners: `game/render/cull.cpp` (`Cull::wideConeThreshold`, `Cull::farLimit`).

## Check on HEAD (2026-12-05)

The report's state is format 1; its RAM puts Tomba in area 0, sector 1, at (6780, -905, 3968). At that spot
(`spot 0 0 1 6780 -905 3968` from a New Game state, 16:9) the right half that the report shows as bare hills and sea
draws the village beyond the pond: the stone tower, the torch huts, the fish bowl and Zippo
(`scratch/fan/p110/sheet.png`: the report top left, HEAD top right and after a step right). The object cone and
far limits were opened for the margins in 0080, 0082 and 0084.

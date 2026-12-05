---
id: 0116
title: Chains cropped
status: resolved
created: 2026-12-05
---

# 0116 — Chains cropped

User, 2026-11-20, Fedora (feedback report `20261120-201912-chains-getting-cropped`, Tomba!): "Chains getting cropped"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261120-201912-chains-getting-cropped` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (2026-12-05). The chain: drawn whole on HEAD at the report's camera (below). The lava beside it:
`game/render/lava_floor.cpp` (`LavaFloor::draw`, A01 FUN_801311FC).

## Observed

The user's mark (x 81-96%, y 46-81% of `screen.png`) frames the hanging chain over the lava: its top stops at
y ~65% with nothing above it, on a slant where the chain crosses the 4:3 picture's right edge (sink x 1680 of
1920). The lava right of the walkway is black past the same edge.

## Check at the report's camera (2026-12-05)

The report's state is format 1, which this build refuses. Its RAM puts Tomba in area 1 (Pipe Area), sector 2, at
(6666, -6845, 9024); `spot 1 0 2 6666 -6845 9024` from a fresh New Game state gives the report's framing (door,
walkway and Tomba at the same screen places). On HEAD at 16:9, ires 0, 4K sink the chain runs whole through the mark up
to the horizontal chain it hangs from (`scratch/fan/p116r/report_vs_head.png`, report left, HEAD right, mark in
yellow). The report build (97ae7e53, 2026-11-19) predates the object cone widened by the side edge's ratio
(40aab334, 2026-12-01, issue 0080, `Cull::wideConeThreshold`); that this change is what made the chain whole is
inferred from the dates, not shown by a run of the old build.

## Cause (lava)

The lava floor below the chain stopped at the 4:3 edge, the black wedge beside it.

`A01:FUN_801311FC` (the lava floor, called by the scenery walker `FUN_80132358`) keeps a cell only when some corner
has SX < 320, so every cell wholly in the right margin was dropped.

## Fix (lava)

`LavaFloor` (`game/render/lava_floor.cpp`) owns FUN_801311FC and culls its cells over the draw window
(`horizontal_cull::forDrawWindow`). At 16:9 from the spot, walking right, the lava fills the right margin where it
was black (`scratch/fan/p116/sheet_fix.png`: before above, after below). At 4:3 the override differential
(`PSXPORT_OVERRIDE_DIFF=0x801311FC`) matches the guest body on 19 of 19 sampled calls in RAM, scratchpad and GTE.

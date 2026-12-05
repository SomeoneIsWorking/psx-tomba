# 0116 — Chains cropped

User, 2026-11-20, Fedora (feedback report `20261120-201912-chains-getting-cropped`, Tomba!): "Chains getting cropped"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261120-201912-chains-getting-cropped` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (2026-12-05). Owner: `game/render/lava_floor.cpp` (`LavaFloor::draw`, A01 FUN_801311FC).

## Reproduction (2026-12-05)

The report's state is format 1, which this build refuses. Its RAM puts Tomba in area 1 (Pipe Area), sector 2, at
(6666, -6845, 9024); `spot 1 0 2 6666 -6845 9024` from a fresh New Game state reaches the spot. At 16:9 the hanging
chain draws whole up to the horizontal chain it hangs from, in the right margin too (the object cone cull opened
for 0080). The lava floor below it stops at the 4:3 picture's right edge: the right margin past it is black, the
same black wedge the report shows beside the chain.

## Cause

`A01:FUN_801311FC` (the lava floor, called by the scenery walker `FUN_80132358`) keeps a cell only when some corner
has SX < 320, so every cell wholly in the right margin was dropped.

## Fix

`LavaFloor` (`game/render/lava_floor.cpp`) owns FUN_801311FC and culls its cells over the draw window
(`horizontal_cull::forDrawWindow`). At 16:9 from the spot, walking right, the lava fills the right margin where it
was black (`scratch/fan/p116/sheet_fix.png`: before above, after below). At 4:3 the override differential
(`PSXPORT_OVERRIDE_DIFF=0x801311FC`) matches the guest body on 19 of 19 sampled calls in RAM, scratchpad and GTE.

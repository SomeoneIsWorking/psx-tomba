---
id: 0133
title: The ending's skies and sea stop at the 4:3 edge
status: resolved
created: 2026-12-09
---

# 0133 — The ending's skies and sea stop at the 4:3 edge

Found by the 2026-12-09 widescreen and interpolation scan (S005, S006): one hidden unpaced run per `warp` area, boss,
door, game over, ending and subscreen at 16:9, ires 0, fps60 1, sink 3840x2160 (`scratch/tombascan/`).

## Reproduction

`pick tomba2` with `PSXPORT_AUTO_SKIP=1`, 1500 frames, then `warp 21/0` (A0L, the ending's shots) and a `pshot` 500
frames later; `warp 21/4` and `warp 21/5` for the sea shots.

## Observed vs expected

At `21/0` (Tomba and Pansy flying) the blue gradient sky covered only the 4:3 picture: the right margin was black and
the left showed only the clouds over black, while the bird and the clouds drew across the 16:9 width. At `21/4` and
`21/5` the tiled sky and sea stopped a few columns past the 4:3 edge, leaving one margin black. Expected: both fill the
canvas.

## Cause

`otattr packets` at `21/0` names four POLY_G4 at bucket 0x7FF from x 0, and the 16x16 sky and sea sprites at `21/4`
span x -22 to 330. Both come from A0L's backdrop draw `FUN_8010BE30`, which by the ending's phase byte 0x800BF871
draws: at phase 1 the day sky `FUN_8010BB64` (while 0x800BFA55 is below 4) and nothing else, at 2 and 3 nothing, at 5
the dusk sky `FUN_8010BCA8` and then its tile grid, at 4 and from 6 the grid alone. The two skies write literal x 0 and
0x140 into every band (the day sky A0E `FUN_80114178`'s bands with the first reaching 200 rows higher and no draw
mode; the dusk sky three bands at bucket 0x7FE with their draw mode there), and the grid walks columns `[0, 352)` of
the 4:3 screen: A00's unbiased walk (`FUN_80115598` with no V bias) in A06's 96-byte frame.

## Fix

`TileGridLayer::emitA0l` owns `FUN_8010BE30`: the same phase dispatch, the skies through `GradientBackdrop::draw`
(which now holds A0E's and A0L's band tables in one body) and the grid through the shared walk over the draw window.
At 4:3 the window is `[0, 320)`, so the packets are retail's.

## Shown

Hidden, unpaced, ires 0, fps60 1, sink 3840x2160: `21/0`, `21/4` and `21/5` at 16:9 before (left) and after (right) in
`scratch/tombascan/fix_before_after.png`, the sky and sea across both margins; two runs of the fixed build give the same
pictures. At 4:3 the same three shots and A0E's arena (`warp 14/0`, also at 16:9) are byte-identical to the build before
the change, two runs each (`scratch/tombascan/identity.txt`).

Not owned: A04's band sky `FUN_80118448` (four bands from 200 rows above the pitch row to 600 below, colours 0xEA9898,
0xCB4F4F and 0xAC0606, then its draw mode at bucket 0x7FF; drawn while 0x800BF816 is 0 and Tomba's 0x800E7EAA is 0x2C
or more), which no warp reaches; it still spans `[0, 320)` and joins `GradientBackdrop`'s table once a route shows it.

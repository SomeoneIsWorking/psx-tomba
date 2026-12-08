---
id: 0126
title: Water raised through the posts, the ground checkered under it
status: resolved
created: 2026-12-08
---

# 0126 — Water raised through the posts, the ground checkered under it

User report on Fedora, 2026-12-07, build `46ca949b-dirty+psxport-ba697d09`, the user's settings (better water, sea
and sky, sea swim, perspective, steady vertices on): a surprised reaction (present 930;
`~/.config/tomba2/bug-reports/20261207-200455-yo-what/`).

The area with the waterfalls and the posts (A00, past the town). In `screen.png` the water surfaces look raised and
cut through the wooden posts, the cliff block and the bushes; the ground at the lower left shows as dark checkered
squares; water planes are drawn over things that should be in front of them.

## Cause

Not the water: the picture is the same with better water, sea and sky, sea swim and every other setting toggled,
and right at 4:3. The A00 ground gather (`GroundFootprint`, FUN_8013F4DC's list of at most 0xFE cell slots) lists
the cells of its lengthened triangle row by row from the far end. At 16:9 with the draw distance the triangle holds
more cells than the list (254 listed, the cap; 221 at 4:3), so the rows nearest the eye were the ones left out: the
ground and posts under Tomba were never drawn and the water records behind them showed through.

## Fix

`GroundFootprint::a00Gather`: when the cells overflow the list, the farthest from the eye are left out and the rest
are listed in the guest's order; below the cap the list is unchanged.

## Evidence

From the report's state, unpaced at ires 0 and 3840x2160, frame 30: `scratch/water/x1.png` (before on the left, the
fix on the right). The fix's picture is byte-identical over two runs. CPU all threads there rose 11.6% with better
water on and 8.4% off: the near ground is drawn again. Better water costs 1.82x water-off in this view before the fix
and 1.88x after (all-threads total), far over 0121's 1.05x at the pump; not addressed here.

## Status

Resolved.

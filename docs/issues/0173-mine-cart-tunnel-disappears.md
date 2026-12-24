---
id: 0173
title: The tunnel and the track disappear during the mine cart ride
status: resolved
created: 2026-12-24
---

# 0173 — The tunnel and the track disappear during the mine cart ride

Player report, 2026-12-24, Windows, v0.3.0: visual bugs in the "trolley" section. The log begins after any ride (areas
4, 5, 0, 1, 4, 5, 6, 2, 6) and names no defect of it, so the section is read from the words: the mine cart ride is A03,
`warp 3/0` from any running field, which hands Tomba to A01 entry 4 at its end.

With the brake held from "Go!", the whole tunnel and the track are gone from about 0'08" to 0'11" of the ride's clock:
the cart runs over black. Without the brake, at 0'02", black wedges cut both bottom corners at 16:9. Widescreen is not
needed: 4:3 with the default draw distance shows the same black stretch.

## Cause

The same as 0126, in another area. The ground gather of an area lists the map cells of its view triangle, row by row
in z, and stops at the list's 0xFE slots. `GroundFootprint` lengthens that triangle by the draw distance (100% by
default) and opens it to the wide window. A03's map is one long course folded over itself, so its longer triangle
holds far more cells: at 0'02" 86 as retail casts it, 117 at 16:9, 380 at 16:9 with the draw distance. Where the
camera looks toward lower z the list fills from the far end and the cells round the cart are the ones left out. 0126
fixed only A00, whose list and loop are native.

## Fix

The port owns every area's list and it has no limit (plan 0175), so the ride keeps its whole draw distance. The first
fix, `GroundFootprint::gatherFitting`, took the added draw distance back until the cells fitted the guest's list; plan
0175 replaced it the same day. The evidence below is that first fix's; the plan holds its own.

At their entry points the other areas list far fewer cells (A07 172, A02 112, the rest under 70).

## Evidence

From saved states, hidden on the Ally (Linux, RADV), unpaced, `ires=0`, `fps60=1`, sink 3840x2160, 16:9, vector HUD on:
`scratch/trolley-0173/compare.jpg` (rows: before, after, retail reach at 4:3 without in-betweens; columns: 0'02", 0'06",
0'08", 0'10"). The ride was then looked at from start to "Goal!" on contact sheets, a picture every 12 to 25 logic
frames, real and in-between (`scratch/trolley-0173/ride-*.jpg`).
Between 0'00" and 0'11" only the sampled spots were looked at on the fixed build. The first frames of `ride-1.jpg` are
black because the saved state holds the list the old build made.

With every optional visual on, consecutive real and in-between presents at 0'02", 0'06", 0'08" and 0'59" show the
tunnel complete and no jump (`visuals-1.jpg`, `visuals-2.jpg`), apart from the wedges of 0174. Pictures 150 frames
after `warp 0/0`, `2/0` and `7/0` are byte-identical to the old build's, and the opening's ground is complete.

## Not covered

Dark wedges at the edges of the picture near the cart remain; the 4:3 game has them too: issue 0174.

v0.3.0 has the same gather code (no difference in these files), but its binary was not run. Not checked: Windows, the
paced window, 21:9, and any area away from its entry point.

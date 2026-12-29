---
id: 0172
title: Tomba! 2 graphics break up on the roof reached with the fisherman's hook, and 60 fps stalls
status: open
created: 2026-12-24
---

# 0172 — Graphics break up on the roof reached with the hook

Player report on Quiver, 2026-12-24, Windows, no version given: the graphics break up on the roof reached with the
fisherman's hook, and 60 fps stalls now and then. Not reproduced yet. The stalls may be psxport 0275 (whole-millisecond
waits on Windows, fixed in v0.3.1) or 0105.

## Looked at, 2026-12-24: no defect seen

The report names no area. The likeliest place is the Waterfall of the Heavens (A00), whose two red-tiled tower roofs
are reached over the grapple blocks on the cables: roof 1 (x 19574 to 19830, z 11200, sector 29) and roof 2, with
the blue chest (x 20224, z 6600, sector 31).

Runs of main on the Ally (Linux, Vulkan on RADV, the colour target read in-pass after a sync), hidden, `ires=0`,
`fps60=1`, sink 3840x2160:

- Roof 1, roof 2 and two hut roofs of the town (sectors 6 and 9), standing, walking both ways and jumping, with aspect
  1 and 3 (3 matches the sink, so both are 16:9 here) and the optional looks (solid objects, better water and fire,
  sun shadows, vector HUD, perspective, steady vertices, visual packs) all on and all off. 616 presents, real and
  in-between, were ranked by how far each differs from its neighbours and looked over on contact sheets.
- Single pictures along sectors 28 to 31 and 41 to 50, the porch and door of the second tower, and its inside through
  the game's own way in (entry 0/7).
- The windmill's blade passes right in front of the camera on roof 2 and ends in a straight edge. The device renderer
  at 4:3 with the looks off draws the same edge, so it is the model's shape.
- With Tomba placed inside the tower by the debug position command, the outside is drawn from within it and faces are
  missing. That skips the door's room change; entry 0/7 draws the inside correctly.

0145 (a huge black shape on roof 1, from the 3D rope ladder) is the same place, but came in after v0.2.1 and was fixed
before v0.3.0, so no release carried it.

With the Grapple equipped from the Items tab and the attack pressed while walking on roof 1, then in a fall past the
cable to the aqueduct below (aspect 3, looks on), nothing broke either. It did not latch onto a block in that run, so
the swing up to a roof was not seen.

2026-12-25: the Grapple's latch and swing up, seen twice at the hollow tree of the waterfall's entry (`spot 0 1 28 15616 -3800 11392`, up and Circle, up
held; again from a jump at x 15808): rope, swing, climb and the top drew cleanly, looks off. Blocks elsewhere were not swung from. The black shape the user reported on roof 1 is 0145, and its state loads clean today.

Not covered: Windows and its graphics backends, and any other roof. The next step needs the player's version, graphics
card, settings and a picture from the place.

2026-12-29: two defects found elsewhere could look like this one, and are mended: large near ground pieces dropping out beside the camera (0193), and
in crowded views a world piece taken for text, so letters and pieces changed picture (0191). Not shown to be the cause here.

---
id: 0071
title: 3D objects for flat ones
status: done
created: 2026-12-02
---

# 0071 — 3D objects for flat ones

User, 2026-12-02 (Fedora): replace some flat objects with 3D ones, starting with fences and gems.
Tomba! 2, the title the user named when asked.

## Design

Under a setting (default off), objects the game draws flat (sprites or single textured quads facing the camera) are
drawn as 3D models in their place: same position, size, facing and palette as the guest's draw, lit and depth-tested
with the world. Starting with fences and gems.

1. **Find them.** Which draws are the fences and the gems: their actor kinds or ground-list records, their draw
   sites, how they are placed and animated (a gem's spin or bob). Recorded in tomba2-decomp first.
2. **Models.** A 3D model per object, built from the guest's own texture art (the fence's planks and posts, the
   gem's facets and colours) so it matches the game's look.
3. **Draw.** The flat draw is replaced at its draw site by the model at the guest's place, through the same depth
   and interpolation path as the world (replayed in-betweens included).
4. **Setting.** Saved, default off; off draws exactly what the guest draws.

## Proof

A fence and a gem in A00, on and off, camera turning around them: on, they have depth and turn with the world; off,
unchanged.

## Gems built (2026-12-02)

The gems are tomba2-decomp's gem records (`docs/notes/gem-records.md`): `RecordList_draw` (0x8004CC88) draws kinds
4-10, one gem in seven CLUT colours, as a sprite turning through six frames. With the setting on, `GemModel`
(`game/render/gem_model.h`) draws each of those records, and each spawned gem actor (issue 0097), as a 20-facet solid at the sprite's centre and size: flat
facets in the CLUT's own shades sorted by brightness, lit from a light fixed to the view as the art is, turning about
world vertical by a fifth of a turn per 20 clock ticks. Its vertices go through the GTE with true depth, its packets
into the sprite's bucket, culled as the sprite is. An in-between replay runs ahead of its tick's real draw, so the
turn blends from the last real draw's clock to the one in memory. Checked in A00 entry 9: on, the gem turns on every
present; off, the guest's sprite. The setting is "3D objects" (first named "3D gems and fences") (`PSXPORT_TOMBA2_SOLID_OBJECTS`).

## Fences built (2026-12-02)

A00's rail fences are pairs of back-to-back ground GT4 records with one art (tomba2-decomp `docs/notes/a00-fences.md`).
Back-to-back pairs also carry foliage, a pole, an oar and a rope ladder, so the fence is chosen by its art (page 9,
CLUT 0x2FF2, u 216-254 v 232-255), not by the pairing. With the setting on, `FenceSlab` (`game/render/fence_slab.h`)
takes the record of the pair that the guest draws (the one facing the eye): its packet's corners move half the slab's
depth toward the eye, and a wall joins each run of edges between opaque and clear texels to the hidden face, textured
with the opaque side's texels in three quarters of the face's colour. The slab is three texels deep. The edges are
rebuilt only when the art's texels or CLUT change in VRAM. Everything goes into the record's own bucket, from inside
the entity loop's depth-tested site. Checked in A00 entry 0: on, both fences have depth and the gem behind the hill
fence shows through its gaps and hides behind its rails; off, the guest's quads.

## Ladders built (2026-12-16)

User, 2026-12-16 (Fedora): "work on Tomba 2 3D ladders and maybe more 2D objects to 3D conversions".

A00's ladders are back-to-back ground GT4 pairs like the fences, chosen by art: the pole ladder (page 0xB, CLUT
0x3EF3, by the huts) and the rope ladder (page 0xC, CLUT 0x3032, on the big tree). With the setting on,
`LadderModel` (`game/render/ladder_model.h`) reads the art's bars once per art change: rails are texel columns opaque
over 0.7 of the height, rungs rows opaque over 0.4 of the columns between rails. Each bar is drawn as an eight-sided
cylinder along the card's plane, its radius half the bar's width, its sides textured across the bar's texels and
shaded by how far they turn from the eye; sides facing away are skipped. The guest's packet stays, hidden inside the
cylinders. The card geometry, the art's texel reads and the GTE projection the fence and ladder share are
`GroundCard`, `CardTexels` and `projectGround` (`game/render/ground_card.h`). Checked in A00 with Tomba moved to the
hut ladder (sector 1, x 11600): on, rails and rungs are round and turn with the camera; off, the guest's quads.

## Ropes built (2026-12-16)

User, 2026-12-16 (Fedora), circling the ropes below A00's cliff ledges: "You can also try tying these ropes better".

They are the rope bridge's four ropes (`FUN_801341E8`), each a flat strip from a deck corner to a fixed anchor on the
ledge, drawn by `FUN_80134064` (tomba2-decomp `docs/notes/sector-visibility-gates.md`). `BridgeRope`
(`game/render/bridge_rope.h`) replaces that function: off, it builds the guest's strip; on, the rope is a round bar
with its art wrapped across the half facing the eye, through the guest's own submit (`QuadRtptSubmit`, bias -8) under
the rope's rotation from the caller. Checked in A00 entry 6: on, round ropes; off, byte-identical to the build without
the override (two runs each, same state and step).

A first version stood a stake at each rope's guest anchor; the user rejected it ("What is that? ... you can't do stuff
like that"): an anchor can sit at a ledge's lip or on rock, so that stake floated in front of the cliff. A tie must sit
on ground the ground map shows is there, not on the rope's anchor alone.

Tied (2026-12-16). Each stake stands at the first place 40 to 160 units behind its anchor, away from the deck, where
`GroundSurface` finds drawn ground at the stake's centre and all round it within 12 units of height; its foot is sunk
under the lowest of those. The rope runs from the deck to a tie on the stake, keeping the guest's bias up to its anchor
and sorting at its own depth beyond, as the stake does. A rope with no such place keeps the guest's anchor. Near-left
stands 60 back (40 back is the rock slope rising into the side cliff), the other three 40. Checked from entry 6, from
the near ledge and from the far ledge (`spot 0 6 17 14500 -2320 6150`): each stake's foot is on the ledge's grass, and
Tomba and the fisherman sort in front of the stakes and the rope behind them.

## Chains built (2026-12-16)

User, 2026-12-16 (Fedora): "Just reminded me of 3D chains also".

A01's chains are flat GT4 pieces, one per 0x50 units, through A01's quad submit 0x80133F38 (tomba2-decomp
`docs/notes/a01-chains.md`). Under `ModSettings::solidObjects`, `ChainModel` (`game/render/chain_model.h`) draws each
piece as two round links, a side-on one at its top and a face-on one at its middle, from the piece's own corners, art
and corner light. A link is one swept tube of round wire (shared sections at each joint, six sides, Gouraud-lit from
its normals against the eye, the art's rim metal as its texel) sent as host packets after their OT slots under their
own host-only draw site, which psxport's depth test marks (`ChainModel::kSite`, `DepthOrder::Polygon`): the links test
and write depth per pixel, so they interlock. The end piece is the side-on link that closes the chain (issue 0147).
Pieces are culled by the links' own extent, and a culled piece is not reported to the guest as dropped, since the guest
then skips the next one (issue 0156). A piece whose links the host packets have no room for falls back to the flat
piece, whole. The round bars, ropes and links share one owner, `RoundBars`
(`game/render/round_bar.h`), and the ladders share its side angles and light.

A first build drew each link as separate flat-shaded tubes sorted only by OT bucket; the user: "those chains look
really bad", "you can render them natively". Checked in A01: smooth interlocking links in the chain's metal colour; with
the option off, A00 entry 6 was byte-identical across runs and to the earlier build.

## Pulleys (2026-12-16)

User, 2026-12-16 (Fedora): "I was thinking we can use pulleys for the bridge also"; then "lower the pulleys", "I think
the pulleys should be on the side of the cliffs, not on top", and "chains should be iron color".

The bridge's ropes run almost straight up the cliffs from a deck far below to anchors on the ledges. Each rope now
comes up over an iron pulley on the cliff face at its ledge's lip and runs on to its anchor. Walking from the anchor
toward the deck, the lip is the last drawn ground before it falls more than six units a unit across (A00 draws its
cliffs as such slopes, not as drops). The wheel's top is level with the lip, and it sits as near the face as its rim
clears the face's ground. It turns in the rope's upright plane on an axle held by two arms that run back into the rock
under the lip. The rope meets the wheel's outer side, away from the rock, and leaves over its top. The wheel,
groove, flanges, axle and arms follow the rope's thickness (`Pulley::of`). A rope with no such lip, or whose wheel
cannot clear the face, keeps the guest's straight run. Wheel, fittings and the chains are untextured Gouraud iron
(`kIron`, `BarArt::metal`), lit from their normals against the eye. Rope and pulley go on their own host-only draw
site, depth-tested as the chains' are (`BridgeRope::kSite`). Checked from entry 6 and from the far ledge: a pulley at
each lip with the rope over it; off, byte-identical to the earlier build.

As it stands (2026-12-22, issues 0142 and 0143): the deck's ends bob up to 60 units with the bridge, so the pulley is
fixed to the cliff instead. `BridgeRope::lipAt` walks the drawn ground from behind the rope's anchor toward the deck to
the last point before it falls more than two units a unit across; the hub is level with that lip and its flanges just
clear it. The rope is a round bar from the deck's corner to the hub. The wheel is projected under the camera alone,
from the hub, so the rope's turning rotation cannot move it. No rope runs over the ledge to the guest's anchor. With no
ground drawn there the rope keeps the guest's straight run and has no pulley.

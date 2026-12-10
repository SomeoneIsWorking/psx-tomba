---
id: 0068
title: Swim in the open sea
status: done
created: 2026-12-01
---

# 0068 — Swim in the open sea

User, 2026-12-01 (Fedora), after plan 0061 extended A00's shore water to the horizon: asked whether Tomba can swim in it. Answered no:
the extension is drawn only, and Tomba walks and swims on the area's floor sectors, which end at the shore. Then: swimming
there is wanted.

## Design

The open sea of A00 (the opening shore and the beach town) is swimmable water out past the shore records, under the
game's own swim rules: on a water floor A00's floor tick `0x8010E408` swims with the Swimming Pig Suit (`G+0x17E &
0x100`, or plan 0063's owned-suit setting) and without it throws Tomba back to a point, as the shore's own water does.

1. **RE.** How Tomba finds his floor in A00 (the sector lookup and the floor kinds the tick reads), which sector kinds
   are water, where the shore's floors end, and what stops Tomba at the shore (fence, wall sectors, area bounds, the
   camera's limits). Recorded in tomba2-decomp first.
2. **Floors.** Under a setting, the floor lookup answers water for points of the open sea past the shore's own floors,
   at the shore water's level, through the owner of the lookup; the shore's own sectors are unchanged.
3. **Reach.** The shore's edge lets Tomba into that water where the game's own water meets it, and the camera follows
   him out; how far out is bounded by what the sea draws (plan 0061's detail and haze).
4. **Setting.** Saved, default off, off under oracle comparison; it implies the plan 0061 sea. Off, the guest's floors
   and bounds are untouched.

## Proof

From the start entry with the Swimming Pig Suit, Tomba walks into the shore water and swims out past where its records
end, the camera following; without the suit he is thrown back as in the shore's own water. Setting off: the shore stops
him as before.

## Step 1 so far (2026-12-01)

A00 has no swimmable sea: its water floors are the cave pools (sectors 22 and 34) and Tomba moves on collision sectors
that are runs along paths; the beach's sector 1 ends at x 3200, where the cliff holds him (decomp
`a00-sea-and-water.md`, "Where Tomba can be in the water"). Swimming the open sea therefore needs a new water sector
past that end, joined to sector 1, with floor lines of water at y -128 and a camera for it. Next: the rest of the
sector record (cells, lines, vertices, the neighbour links) and where a sector's camera comes from.

## Step 1 done (2026-12-02)

tomba2-decomp cc23bd8, `collision-sectors.md`: Tomba moves along each sector's straight run (`Tomba_snapToRun`
0x80047778 every tick), swimming included (A00 `TombaSwim_step` 0x8010A7F8); a run's end passes him to the
neighbour byte at that end (`+0xA`, low at (x0, z0), high at (x1, z1)), and sector 1's are both 0, so x 3200 holds
him. The camera follows the run heading (`G+0x140`, from the endpoints), so a sea run brings its own camera. Water is a
line `{0xC101 or 0xD101, y, dy, tangent}`, y -128 at sea level. So the open sea is one more sector: a run out from
sector 1's x 3200 end, linked both ways, its cells holding a water line at y -128 over the seabed's floor, added to
the layer table under the setting.

## Built (2026-12-02)

`SeaSector` (`game/world/sea_sector.cpp`), setting "Swim in the open sea" (`PSXPORT_TOMBA2_SEA_SWIM`, saved, default
off; it turns the plan 0061 sea on with it). Before `Collision_areaInit` reads A00's sector table (tomba2-decomp
c21392e), it copies the table into RAM A00 leaves unused (0x8014E944) and appends two water runs, joined low end to
high end as the area's own chains are: sector 51 from the beach's cliff end at x 3199 out to x 0 along z 3968, and
sector 52 from there along x 0 to z 0, past the shore records' edge at z 1800. Runs cannot go below 0: the guest
orders run ends unsigned. Each cell is a leaf on one water line, 0xC101 at y -128. The beach's fence (its first cell's
0x48 line) still stands; Tomba jumps it and drops off the cliff into the sea.

Proof, start entry spotted at x 3400 on the beach (`spot 0 0 1 3400 -704 3968`), holding left and jumping the fence:

- With the Swimming Pig Suit (`G+0x17E` bit 0x100) he enters mode 0x1D in sector 51, swims to x 0, turns into sector
  52 and swims to z 0, the camera following side-on (`scratch/p68/on/s6.png`, `s12.png`, `s24.png`).
- Without it the hazard state (modes 2/4) puts him back on the beach at x 3940 in sector 1.
- Setting off: retail table and backdrop; he stays at the fence, x 3322.

Swimming close over the water showed the shore records' near surface quads dropped by the guest's near gate while
`ShoreWater` still counted them, leaving bare seabed under the eye; `ShoreWater` now counts records as the ground
emitter draws them. The shade seam left at that edge is issue 0087.

## Ground on the sea run (2026-12-03, issue 0095)

The sea run's cells follow the drawn ground (`GroundSurface`) instead of one water line: the grass ledge and cliff
beyond the beach fence are floors, the sea is water, the fence blocks a walk from either side and the cliff stops a
swimmer. Issue 0095 has the proof.

## Sea run clear of the origin (2026-12-06, issue 0120)

`Collision_sectorFind` (0x800490E4) takes the first run whose box, widened by 128, holds the probe and falls back to
sector 1 when none does. An actor initialised before its position is set probes (0, 0), and sector 52's box held it,
so A00's barrel pig took sector 52 and was later snapped to x 0 and thrown along it into the void. Sector 52 now ends
at z 192, the first cell edge clear of the origin by that margin; the swim reaches z 192 instead of z 0.

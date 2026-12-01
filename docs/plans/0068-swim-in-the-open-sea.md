# 0068 — Swim in the open sea

User, 2026-12-01 (Fedora), after plan 0061 extended A00's shore water to the horizon: can Tomba swim in it? Answered no:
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

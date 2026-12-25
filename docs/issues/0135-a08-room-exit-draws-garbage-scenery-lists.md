---
id: 0135
title: Leaving A08 room 7 or 9 for an open-field entry draws garbage scenery lists and stops the product
status: resolved
created: 2026-12-10
closed: 2026-12-10
---

# 0135 — Leaving A08 room 7 or 9 for an open-field entry draws garbage scenery lists and stops the product

Features: S017.

Found by the S017 transition walk (`scratch/tscan/`): every area entry through `door`, then `warp` and `leave` 0, 5-9
to each area.

## Reproduction

`PSXPORT_AUTO_SKIP=1`, 1500 frames, `door 8 16` (A08 room 7), 300 frames, `door 8 17`. The same from `door 8 19`
(room 9) to `door 8 17` or `door 8 20`. Hidden and unpaced, ires 1; reproduces from boot every run
(`scratch/tscan/out/r817b.log`, `door3.log`).

Not reproduced: `door 8 17` from boot or from room 8 (`door 8 12`), `door 8 0` from room 7, and room 7 to `door 0 0`
then `door 8 17` (`scratch/tscan/out/var/`).

## Observed vs expected

On the first field frame after the arrival (sm 2/1/2/1) the product stops: with the watchdog on it aborts on
`[gpu-device:error] GP0 word 0x02303030 at 800C3B5C (packet 800C3B40) behind an unfinished VRAM read begun by packet
800C3B40` (or a 1 s STUCK in `Render::gpuDmaQueueSync`); with it off the walk saw no frame boundary for 120 s.
Expected: Tomba in the field at entry 17, as from boot.

## Cause, as far as traced

A08's scenery walker `FUN_8012A7CC` (reached through a pointer, no static caller) hands its GT3/GT4 leaves
`0x80140FBC`/`0x801411D8` lists at 0x801E98A8-0x801EE844 whose records carry no polygon code (first words 0x6A.., 0xFF..,
0x00..): about 120 such lists on the arrival frame, none on the same arrival from room 8. A GT3 record whose word 0 is
0x02111111 becomes a 9-word packet holding a fill and a GT3 head, which runs on into the next packet until a 0xC8 word
opens a VRAM-to-CPU read; psxport does not model GP0 words behind a read and aborts there (hardware would carry on and
draw garbage). Clearing the room bytes 0x800BF816-818 before the warp does not change it, so the stale state is not the
room flag at load time. Open: which owner keeps room 7's and room 9's scenery state into the reloaded area, and whether
the game's own exits ever leave these rooms by a field transition (if not, the route is the warp's alone).

## Cause

The port's native area load (`Sop::transitionAreaLoad`, MAIN `FUN_800452C0`) diverged from retail in A08's tail.
A08's descriptor maps class 15 and class 8 to the same offset; the loader loads the entry's scenery set into class 8
and moves class 15 past it by 0x11000 (`lui a0,1; ori a0,a0,0x1000` at 0x800454CC). The port added 0x1000. Arriving
at entry 16 or 19 runs Tomba's room init (A08 `FUN_80112238` → `FUN_80113780`), which loads room 7's file 0x18 or
room 9's 0x1E into class 15 (`FUN_80114C78` → `FUN_80045258(set, 15)`); with the short offset that landed 4 KB into
the scenery lists (class 8 0x801E88E8, class 15 0x801E98E8). A same-area transition takes the loader's quick path
(retail too: collision grid only, no reload), so the walker then drew the overwritten lists. The port also swapped
the sets for entries 16-20 and 21+ (retail 0x24 and 0x28).

(a) Every arrival at entries 16 and 19 overwrote the lists, whatever led there, and they stayed overwritten until a
full area load: any later draw of the overwritten cells in A08, through a same-area transition or the rooms' own way
out, hit it. A08 writes ten same-area destinations itself (`FUN_8010ABB0`, `FUN_8010AE10`, `FUN_8010AF38`: 8/2-5,
8/9, 8/13, 8/17, 8/18, 8/21, 8/22, keyed on Tomba's sector); which of them the rooms use was not traced (Tomba's
sector reads 0 in both rooms, and no key-7 door waits for release at the arrival). The defect was the port's, not
the warp's. (b) No owner kept room state: the room file itself, written at the wrong address, was the stale data.

## Fix

`Sop::transitionAreaLoad` adds 0x11000 and picks retail's sets. Two runs of `door 8 16` then `door 8 17` arrive at
entry 17 with Tomba controllable (0x1F800137 = 0, room bytes 0), class 15 at 0x801F98E8, identical pictures and
guest counters; `door 8 19` then `door 8 17` and `door 8 20` arrive the same; `door 8 18`, 21, 24 and 16 from boot
draw their scenery (`scratch/a08room/runs/`, `sets2_sheet.png`).

The GPU's named fault on GP0 words behind an unfinished VRAM-to-CPU read stays: it fired on guest garbage, and no
retail path relies on what hardware does there.

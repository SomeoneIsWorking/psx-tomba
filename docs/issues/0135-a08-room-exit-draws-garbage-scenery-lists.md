---
id: 0135
title: Leaving A08 room 7 or 9 for an open-field entry draws garbage scenery lists and stops the product
status: open
created: 2026-12-10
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

The walk sidesteps it by leaving A08's rooms for `0/0` first.

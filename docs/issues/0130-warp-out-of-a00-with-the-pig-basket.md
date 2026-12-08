---
id: 0130
title: A warp out of A00 while Tomba carries the pig basket faults in his init
status: closed
created: 2026-12-08
closed: 2026-12-08
---

# 0130 — A warp out of A00 while Tomba carries the pig basket faults in his init

From either bug-report state (`20261207-200455-yo-what`, `20261207-200922-chunks-of-water-disappearing`), any warp
out of area 0 (`warp 1/0`, `warp 2/0`, `warp 7/0`) faulted on the first frame of the new area: the guest call from
`ActorTomba::frameTick` reached pc 0 ("guest jal required a completed guest call ... at 0x00000000"). The same build
warped cleanly from a land state.

Cause: not water. Both report states have A00's pig-basket quest byte `0x800BF9E5` at 6 (Tomba carries the basket);
the land state has 4. Tomba's init FUN_800682C4 calls A00's FUN_8011740C at a fixed address when the byte is 6, to
spawn the basket with him again (tomba2-decomp `docs/notes/a00-pig-basket.md`). In area 1 that address is the middle
of an unrelated A01 function, which unwound into LoadImage's epilogue with a zero return address.

Fix: `DevWarp::applyArmed` (`game/core/debug/dev_warp.cpp`) sets the basket down, byte 4, A00's own at-rest value,
when a warp leaves A00 with it carried. Shown: `warp 1/0` from both states and `warp 7/0` from `yo-what` arrive with no
fault (`scratch/coop/0130/warp-from-water.png` in the main checkout).

Player path: a door out of A00 goes through the same field transition and the same init, so retail code would fault
the same way if A00 let Tomba leave with the basket. The port does not change that path; whether A00 blocks its exits
while the byte is 6 is not checked.

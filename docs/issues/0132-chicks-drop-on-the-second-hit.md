---
id: 0132
title: the chicks should drop on the first hit but they did in the second
status: open
created: 2026-12-08
---

# 0132 — the chicks should drop on the first hit but they did in the second

User, 2026-12-08: the chicks should drop on the first hit, but they dropped on the second. Same session as 0131
(`scratch/crash-ally-1208/pad_session.pad` in the main checkout).

Traced in the replay, no port defect found yet:

- Both eggs (handler FUN_80125E0C, on the seesaws) came loose only by grab and throw (egg state 2/1 at f924 from
  the grab, 2/2 at f939 from the throw, then FUN_801261FC → FUN_80125C4C). The egg contact byte +0x2B stayed 0 the
  whole run, under `PSXPORT_EXEC_INTERPRET` too; the seesaw rocked (substate 1) at f628 and f852-908 but never
  reached its launch case (0x8014A270 never set).
- The drop at the nest (FUN_80126C00) needs Tomba's action halfword G+4 == 0x1401, sector G+0x2A == 3, scratch y
  `0x1F800162` < -0x9C3 and the owner's +0x24 cooldown at 0. The three 0x14 actions came at f2481 (y -1792),
  f2494 (-2188) and f2507 (-2583); only the third passes the height test, and that drop is the one that crashed
  (0131).

Open: which "hit" the user means is not settled by this recording, whose first real drop crashed. The height test is
the guest's own; a second session with the report is needed to compare a hit below the nest against retail.

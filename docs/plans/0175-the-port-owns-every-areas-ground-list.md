---
id: 0175
title: The port owns every area's list of ground cells, with no limit of its own
status: in-progress
created: 2026-12-24
---

# 0175 — The port owns every area's ground list

The user, 2026-12-24: how many ground cells can be listed at once is the port's to decide, not the 1999 game's.

Today only A00 has it (0126): its gather and its entity loop are native, and `GroundFootprint::list` keeps every cell
host-side while the guest's 0xFE slots are written as the guest would. The other areas and the opening's SOP gather into
the guest's list, and `GroundFootprint::gatherFitting` (0173) takes the draw distance back until the cells fit.

## Design

1. The native gather collects an area's cells host-side, whatever their number, and writes the guest's list as the guest
   would, for any guest reader left.
2. Each area's cell loop (the copies of A00's `0x801401B8`) draws from the host list. One shared native loop with the
   area's differences as data, not a copy per overlay.
3. `gatherFitting` goes, and the full draw distance holds everywhere.
4. Whatever else has a fixed size on that path (packet pool, ordering table, records) is checked at the largest list and
   grown the same way where it is the limit.

## Done when

- The mine cart ride at 16:9 and 21:9 with the draw distance at its highest shows every cell of its view, whatever the count.
- Every area's entry picture at 4:3 with the draw distance off is byte-identical to before.
- The cost at the longest list is measured and recorded.

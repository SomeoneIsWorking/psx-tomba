---
id: 0166
title: A better look for the sand below the chute
status: done
created: 2026-12-22
---

# 0166 — A better look for the sand below the chute

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-213217`. Each folder holds the state.

The sand seen through the pit's lower opening is one flat brown face. Give it the sand's texture and shape. Low priority.

Done 2026-12-22: under 3D objects `SandHeap` (`game/render/sand_heap.h`) draws that face as a heap in the pit's own sand
art. Seen from the report's state.

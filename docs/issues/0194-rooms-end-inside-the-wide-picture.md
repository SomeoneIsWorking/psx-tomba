---
id: 0194
title: Some Tomba! 2 rooms end inside the 16:9 picture
status: open
created: 2026-12-29
---

# 0194 — Some Tomba! 2 rooms end inside the 16:9 picture

The room scan of 2026-12-29 (`warp`, 16:9) shows black past the end of the room's scenery at 5/1 and 5/3 (the Kujara
Washing Shed, a wedge at each side beyond the ladders and the crates) and in the lower right corner of 4/6.

The 4:3 picture stops short of these edges (5/1 and 5/3 looked at with every enhancement off). The rooms were first taken
to hold no more scenery there.

Cured at 5/1 and 5/3: A05's plain ground pair (0x8013484C/0x80134B74) was still guest code, which drops every piece
outside the console's 320 columns. A04's thawed pair (0x801175FC/0x801178A0) was guest code too. Both are native now
(`UnlitModelEmitter`) and cull over the draw window. Seen 2026-12-29 (hidden, 1080p sink): 5/1, 5/2 and 5/3 are whole to
both edges at 16:9, and A04's thawed rooms (4/0, 4/2, 4/5) look right.

Not cured: 4/6. Its wall and floor end there in the 4:3 picture too, so the room is built to end; the wide picture shows
more of the end. A stop for the view at the room's sides would hide it, as Tomba! 1's `RoomView` does.

9/0 and 0/7 also show black at the left, but far enough in that the 4:3 picture has it too: the game's own.

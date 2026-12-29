---
id: 0194
title: Some Tomba! 2 rooms end inside the 16:9 picture
status: resolved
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

Cured at 4/6 (the wheel room): its right wall ends about 10 columns inside the 4:3 picture's edge, so everything past it
was black at 16:9. The view now stops at that end and gives the columns to the left, where the room goes on
(`RoomSides`, as Tomba! 1's `RoomView`). Seen 2026-12-30 (hidden, 1080p sink, in-betweens on) from the arrival until the
camera stands: the wall reaches the right edge but for a strip of about 3% of the width once it stands, as in 4:3, and
the view slides without a jump. The dark corner at the lower right is the floor's front end, in 4:3 too.

9/0 and 0/7 also show black at the left, but far enough in that the 4:3 picture has it too: the game's own.

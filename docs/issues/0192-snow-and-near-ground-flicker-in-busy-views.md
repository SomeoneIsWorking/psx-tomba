---
id: 0192
title: Falling snow and the mine cart's near ground flicker in busy views
status: resolved
created: 2026-12-29
---

# 0192 — Falling snow and the mine cart's near ground flicker in busy views

Found by reading while looking for 0191. In a view that fills most of the packet pool, A04's falling snow
(`DustField`) and A03's cut ground pieces (0174) draw on one pass and are refused on the next.

Cause: `PacketPool::end()` gave the end of one of the guest's two pools, picked by the buffer byte 0x1F800135. The
port fills both pools as one from `kBase` on every pass, so on every other pass the room was measured against the end
of the first half, and what asked for room was told there was none.

Fix: room is measured against the end of the whole pool less its reserve (`PacketPool::hasRoom`, `fits`), and the snow
hands a full pool over first (`makeRoom`), as the ground does.

Looked at after the fix, 2026-12-29: snow at `warp 4/1`, `4/3` and `4/4` while walking and the cart ride's first two seconds, real and in-between
pictures: the snow is in all of them. The flicker itself was not caught in a picture before the fix; the cause was read from the code.

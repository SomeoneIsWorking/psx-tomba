---
id: "0026"
title: A full packet pool or an empty sprite frame ended the program
status: resolved
created: 2026-12-26
---

# 0026: A full packet pool or an empty sprite frame ended the program

Cause: the game never tests the end of its 0xC000-byte packet pass, and the native drawers aborted there. A sprite frame with no parts and a
loading card of another layout aborted too.

Fix: with less than 0x3000 bytes free the pass's packets go to the host and it starts over (`PacketPool::makeRoom`, psxport 0305); the other two
are logged and not drawn. The flip's table compaction is skipped, since it would drop the entries those packets are drawn at.

Seen 2026-12-26 with the hand-over forced past 0x800 bytes: 9104 hand-overs over ten rooms, each room whole, no lost packet logged. The most a pass
held in the scan of every area was 0x848C.

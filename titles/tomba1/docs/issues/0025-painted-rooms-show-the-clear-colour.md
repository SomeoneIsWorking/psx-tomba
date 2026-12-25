---
id: "0025"
title: Painted rooms show the clear colour beside their picture
status: resolved
created: 2026-12-26
---

# 0025: Painted rooms show the clear colour beside their picture

Seen at 16:9: blue beside 6/1 and 6/2, grey beside 8/1 and 8/3, and a black side in 6/1, 9/1 and 9/2 although the picture goes on at the other.

Cause: `PaintedRoomProjection` knew the picture list only for the overlays of areas 2 and 5, and let the view stand past the picture's edge.

Fix: any room without model blocks takes its picture from the resident list drawer, and its view stops at the picture's edges as an overhead
room's does. A picture 320 columns wide has black sides.

Seen 2026-12-26 at 16:9: 6/1 at both ends, 9/1 and 9/2 filled; 6/2, 8/1 and 17/5 stand between black sides.

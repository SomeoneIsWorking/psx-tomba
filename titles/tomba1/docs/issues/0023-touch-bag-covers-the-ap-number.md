---
id: "0023"
title: The touch bag button covers the end of the AP number at 16:9
status: resolved
created: 2026-12-25
---

# 0023: The touch bag button covers the end of the AP number at 16:9

Seen while filming the trailer's takes (plan 0182), at 1920x1080 with the touch buttons shown: the bag button stands on the right end of the AP box,
over the last digit. The box does move left when the buttons come up, but not far enough. The stick's ring also stands over the lives count, which
stays readable.

To see it: `python3 tools/trailer.py t1_touch`, any picture after the first tap.

Cause: with the touch buttons shown the gauges stand at the edges of the 4:3 picture, and both the bag button and the stick reach into it.
Fix: the bag stands below the pause (`controls.cpp`; the spare items button beside it), and the lives count moves to the right of the stick's ring
(`hud_anchor.cpp`, `besideStick`). Seen in `t1_touch`: the AP number and the lives count are clear at 16:9 with the buttons at their usual size and place.

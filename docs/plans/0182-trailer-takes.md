---
id: 0182
title: Takes for a trailer of both games
status: done
created: 2026-12-25
---

# 0182: Takes for a trailer

The Tomba! part of psxport plan 0294: the takes only. Music, cut, captions and upload are psxport's.

`tools/trailer.py` filmed every take with one command, by scripted button presses, and was removed on 2026-12-30 (nothing simulates a press); it worked through psxport's `tools/port/film.py`. A take started from a
moment: a warp from a saved base with the clock and the random seed set, then stepped frames, saved as a state. Two takes that are compared load the
same moment, get the same input at the same picture, and must end at the same position and clock, else they are filmed again.

Seen (2026-12-25, on the Ally, hidden and silent): all 24 takes at 1920x1080 and 60 fps, each looked at as a contact sheet and in single pictures;
the takes of a pair ended at the same position and clock. No music is heard: between the effects the sound is empty.

Left out:

- Draw distance Vanilla against Farthest: at 36 places only a few small far objects differ.
- The downward attack: the boss fight reads better.
- Better water is filmed (`t2_water_off`, `t2_water_on`) but hardly differs at the torrent; the sea, sky and sun shadows of `t2_green_sea` do.

`t1_touch` shows issue 0023 of Tomba! (the bag button over the AP number). `t1_options` shows issue 0022 of Tomba! (Controls opens at its bottom) for about a second; a cut leaves it out.

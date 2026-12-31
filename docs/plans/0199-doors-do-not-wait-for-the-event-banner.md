---
id: 0199
title: Doors do not wait for the event banner
status: planned
created: 2026-12-31
---

# 0199: Doors do not wait for the event banner

The user on 2026-12-31, Tomba! 2: in the original, going through a door while an event's banner is on the screen holds the transition until
the banner's animation and its jingle are over. Read as a wait to be removed, like the loading.

## There (read in the code, not yet run)

The banner is the letter actor FUN_8003AD48 (`beh_cube_text_spawn.cpp`). `0x800BF849` counts the banners on the screen and `0x800ED06D` the
events still queued for one. FUN_80042728 (`BgSceneTransitionSm::readyForProgress`) is true only when both are 0. Some 25 places in
MAIN.EXE and the area overlays call it, and the transition's own step (`BgSceneTransitionSm::body`, case 2) tests the same two bytes. The
port runs the same tests, so it waits as the original does.

## Design

- The door goes on at once. The banner and its jingle play on over the transition and into the next area; no event's banner is lost, those
  still queued included.
- The banner is an object of the area and goes with it on a load, so what is left of it (which event, how far, the queue) has to be carried
  over and shown again on the other side.
- Only doors and area exits. A scripted scene that waits for the banner before it speaks or moves the camera keeps its wait: find which of
  the callers are doors first.

## Check

Finish an event beside a door and go through while its banner shows: the time from the press to the new area is the same as without a
banner, and the banner is seen and heard whole. The same with two events queued, and with a save made during it.

---
id: 0199
title: Doors do not wait for the event banner
status: done
created: 2026-12-31
---

# 0199: Doors do not wait for the event banner

The user on 2026-12-31, Tomba! 2: in the original, going through a door while an event's banner is on the screen holds the transition until
the banner's animation and its jingle are over. Read as a wait to be removed, like the loading.

## In the original

The banner is the letter actor FUN_8003AD48 (`beh_cube_text_spawn.cpp`). `0x800BF849` counts the banners on the screen and `0x800ED06D` the
events still queued for one. FUN_80042728 (`BgSceneTransitionSm::readyForProgress`) is true only when both are 0. Some 25 places in
MAIN.EXE and the area overlays call it, and the transition's own step (`BgSceneTransitionSm::body`, case 2) tests the same two bytes.

## Built

- `BgSceneTransitionSm::fieldStep` overrides the field's fade machine FUN_8002655C for its step 2, the wait: the fade of an area exit
  (`0x800BF839` set) or of a room door (`0x800BF818` 1 or 3) starts at once. Any other fade still waits, as do the scripts, chests and signs, which call FUN_80042728 themselves.
- A room door keeps the area's objects, so the banner plays on. An area exit clears them: as the field is left (`Engine::fieldRun`
  case 6), `CubeTextLedger::requeueShown` puts the banners not yet read (sliding in or holding) back at the front of the game's own
  queue, and case 0 of the next area keeps that queue over its reset. The banner and jingle then play whole on the other side.
- The queue is the game's own memory, so a quick save made during the door holds it. The title's own reset still empties it.
- `banner <event> <0|1>` in the debug menu shows an event's banner without touching the event, and `door` now asks for the fade as a real
  door does.

## Checked (2026-12-31, films of the same saved moment)

- Area door (A05 to A01) without a banner and with two events (one on the screen, one queued): the fade, the walk and the arrival fall on the
  same pictures; the rest of the first banner and the whole second one, with its jingle, play in A01.
- Room door (A05, room 7): the same two banners no longer hold it, and they play on in the room.
- A quick save made in the corridor and loaded there still shows the banner on arrival. No banner comes back once it has left.
- Not checked: a door reached in ordinary play right after an event, as opposed to the debug commands.

## The v0.4.6 release, paused on 2026-12-31

Code and README are pushed (0a86986a) and this PC starts that build; nothing is published. The Linux and Windows packages were being built on the
Ally in the release tree `agents/psx/rel/psx-tomba`. Left: fetch and sign them (the end of the release script), publish with the
notes for 0.4.6, install on the Ally, commit the waiting "Shipped with" lines of psxport plans 0337 and 0339, clean up.

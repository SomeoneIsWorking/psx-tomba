---
id: 0143
title: A00 bridge pulleys swing with the deck, and are absent at times
status: open
created: 2026-12-22
---

# 0143 — A00 bridge pulleys swing with the deck, and are absent at times

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154343`, `20261218-154402`. Each folder holds the state.

The pulleys at the four deck ends move as the bridge sways, though they stand for something fixed to the cliff.
In the second report, at the near end, the pulleys are not there at all and the guest's flat rope stubs show.
Owner: `BridgeRope` (`game/render/bridge_rope.cpp`). Plan 0080 holds the two chosen rope ends.

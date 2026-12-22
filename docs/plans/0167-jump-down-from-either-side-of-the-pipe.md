---
id: 0167
title: Jump down from either side of the pipe
status: done
created: 2026-12-22
---

# 0167 — Jump down from either side of the pipe

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-213824`. Each folder holds the state.

At the ladder band on the mine pipe, only the lane change toward the viewer is offered; jumping down on the far side
should be possible as well. Small.

Built as `PipeJunction` (`game/world/pipe_junction.h`): the guest's junction branch `0x80047B5C` lets him leave the pipe's top
only toward the viewer, and his copy of the junction tag (`G+0x16C`) makes the far side a climb. On that junction the
far side now opens as the near one does, with the tag's side bits cleared so he hops down.

Shown 2026-12-22 from the report's state: up held takes him over the rim and onto the far pipe (sector 0x0F), down held
onto the near one (0x0E), as before.

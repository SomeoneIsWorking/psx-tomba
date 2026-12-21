---
id: 0146
title: The waterfall basin flickers while the camera turns
status: resolved
created: 2026-12-22
---

# 0146 — The waterfall basin flickers while the camera turns

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154624`. Each folder holds the state.

Behind the poles, the rock and water flicker as the camera rotates.

## Cause

The basin's water is guest ground records, but the pale pieces over the rock were the port's own sea ("Sea and sky"),
which runs on under the land behind the basin. `game/render/open_sea.cpp:Painter` sorts each of its tiles into the
ground bucket of the tile's mean depth, and the cliff's triangles are far longer than a tile, so a tile behind the
cliff came before or after it in the ordering table by the camera's angle: whole tiles showed through the rock and went
again as the camera turned. The cliff writes depth, but the tiles, being translucent, never tested it.

## Fix

`OpenSea::markDepth` marks its draws `DepthOrder::Tested`: they draw only where no ground drawn before them is nearer,
and write no depth. psxport lets a title mark a translucent draw so (`docs/presentation.md`, Native depth).

Checked 2026-12-22 walking right from the report's state while the camera swings (130 presents): before, pieces of sea came
and went over the cliff on both sides of the posts; after, the basin's edge is the ground's own and holds. The water, the
fall and the sea outside look as before.

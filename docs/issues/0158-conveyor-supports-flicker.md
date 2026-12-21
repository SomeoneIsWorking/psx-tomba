---
id: 0158
title: The red supports under the conveyor flicker
status: resolved
created: 2026-12-22
---

# 0158 — The red supports under the conveyor flicker

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-213416`. Each folder holds the state.

In the sorting room, the red posts and the belt's edge above them flicker as Tomba rides the belt.

## Cause

The posts' round windows and the belt edge's ends are conveyor wheels, a flipbook of eight frames 16 texels apart that the
word 0x8012C92C picks (`game/render/unlit_model_emitter.h:kA02`). `game/core/frame/draw_motion.h:DrawMotion` blended that word as a
scroll, so where it steps one frame a tick the in-between drew the wheel from the halves of two frames: flat orange
on the posts, pale green on the belt's edge. It steps two frames a tick while both of the room's belt objects live, whose
halfway is a whole frame, so the report's own state never shows it standing still.

## Fix

`RingRule` takes a step: a word that picks a flipbook's frame lands on a whole one, the later at a tie (psxport
`docs/presentation.md`, replay). Where the wheel steps two frames a tick the in-between still shows the one between.

Checked 2026-12-22 riding the belt left from the report's state: before, the post by the belt was flat orange on every
second of 24 presents; after, every one shows a wheel.

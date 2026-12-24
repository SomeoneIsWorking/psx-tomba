---
id: 0021
title: Tomba walks in steps with the keyboard or the d-pad
status: resolved
created: 2026-12-24
---

# 0021 — Tomba walks in steps with the keyboard or the d-pad

Player report on Quiver, 2026-12-24, v0.3.1 on Windows: hardly playable with the keyboard; on the ground he stutters
forward as if the direction were tapped every frame.

## Cause

0018's `PadMode` made the packet the host writes digital, but the pad on the emulated controller port still answered as
an analog one. The guest's own libpad polls that port, so the pad kind at `0x8009C978` went 7, 7, 4, 4, 7 in a loop, and
in the frames with kind 7 the direction was dropped: he stopped and started again every five frames.

## Fix

The title gives its answer once a frame (`GameRuntime::padAnswer`), and psxport's controller port follows it.

## Shown

Area 1/0, the Right key held: before, x moves 20 in 70 frames, with a stop in every five; after, 22 in the first 23
frames, faster each frame, until someone speaks to him. The kind stays 4. No other title turns an analog packet into a
digital one, so none shares the fault.

---
id: 0112
title: Fade flicker
status: resolved
created: 2026-12-05
---

# 0112 — Fade flicker

User, 2026-11-12, Fedora (feedback report `20261112-082718-fade-flicker`, Tomba!): "fade flicker"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261112-082718-fade-flicker` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (2026-11-14, 88673c98 and 4a3de94e; shown on HEAD 2026-12-05). Owner: `game/core/frame/draw_replay.cpp`
(`DrawReplay::noteTrailingFade`), `game/core/engine/engine_field_run.cpp` (`Engine::fieldRun` state 10).

## Observed

The report's `motion.png` (the last 60 presents) is the opening's top-down fisherman shot fading out after the user's
Start (pad frame ~265): from present 31 the real presents step down 117, 110, 104 ... 44, 40 mean luminance while
every in-between stays at full brightness (123.8, 122.8).

## Cause

`Engine::fieldRun` state 10 links its subtractive `ScreenFade` after `fieldFrame`'s draw section, so the
interpolated in-betweens, which replay only the section, drew the shot unfaded.

## Fix

The fade is noted before the draw (`DrawReplay::noteTrailingFade`) and each replay of the interval links it after the
section's steps at the frame's own level (issue 0057, which cites this report).

## Check on HEAD (2026-12-05)

On HEAD the Start that skips the opening also skips this fade (0028d20c: state 9 sets the fade counter to 1), so the
user's input now cuts to black in one step and cannot flicker. To show the fade path itself, the fisherman shot was
reached from boot (narration skipped), Start pressed, and the fade counter (`sm+0x6e`, 0x801FE06E) poked back to 31
after state 10 began; 42 presents dumped unpaced at 16:9, ires 0, 4K sink (`scratch/fan/p112s/seq4`,
`sheet4.png`): mean luminance 139, 139, 132, 132, 125, 125, 118, 118 ... 32, 32, 29, 29, each in-between at its
frame's fade level, no bright present. The fade still steps at the logic rate (a 5-bit raster cannot hold a halfway
level, issue 0057).

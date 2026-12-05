---
id: 0108
title: Tomba 1 scea card and following screen not skippable
status: resolved
created: 2026-12-05
---

# 0108 — Tomba 1 scea card and following screen not skippable

User, 2026-11-12, Fedora (feedback report `20261112-110815-scea-and-this-aren-t-skippable`, Tomba!): the SCEA card and the next screen cannot be skipped

## Reproduction

The report folders (`~/.config/psxport/bug-reports/20261112-110815-scea-and-this-aren-t-skippable` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (checked 2026-12-05). Owner: `titles/tomba1/game/core/frame/screen_skip.h` (`ScreenSkip`).

## Check on HEAD (2026-12-05)

`ScreenSkip` ends each input-less boot screen through its own terminal. From boot, hidden, 16:9: Start on the SCEA card
goes to the logo movie, Start in the logo movie goes to the Whoopee Camp hold, the intro movie follows and Start
there reaches the title; New Game's BOY.STR also ends on Start and the first field follows
(`scratch/fan/t1/sheet.png`, `scratch/fan/t1c/sheet.png`).

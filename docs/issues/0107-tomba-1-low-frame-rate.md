---
id: 0107
title: Tomba 1 low frame rate
status: resolved
created: 2026-12-05
---

# 0107 — Tomba 1 low frame rate

User, 2026-11-12, Fedora (feedback report `20261112-110807-low-framerate`, Tomba!): "low framerate"

## Reproduction

The report folders (`~/.config/psxport/bug-reports/20261112-110807-low-framerate` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (checked 2026-12-05). Owner: psxport `StockLibcd::pumpStream` (Tomba! 1 movies).

## Check on HEAD (2026-12-05)

The report is the Whoopee Camp logo movie (`LOGO.STR`, pad frame 1027). It played at about 6.5 fps when the drive
gave one sector per field; movies now stream at the drive's double speed (`titles/tomba1/docs/project-state.md`
S004). From boot, Start on the SCEA card, then 60 presents of the logo movie dumped unpaced: the picture changes
every 4th present, 15 fps, the movie's authored rate (`scratch/fan/t1b/seq`).

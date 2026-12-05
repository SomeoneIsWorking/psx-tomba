---
id: 0109
title: Tomba 1 needs widescreen
status: resolved
created: 2026-12-05
---

# 0109 — Tomba 1 needs widescreen

User, 2026-11-12, Fedora (feedback report `20261112-110841-widescreen-needed`, Tomba!): widescreen is needed

## Reproduction

The report folders (`~/.config/psxport/bug-reports/20261112-110841-widescreen-needed` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed for the reported screen (checked 2026-12-05). Owner: `titles/tomba1/game/render/` (S005).

## Check on HEAD (2026-12-05)

The report is the first field's opening dialogue ("Hey, you with the pink hair!") at 16:9, where the picture had blue
gaps at both edges. On HEAD from boot (Start through the cards, New Game, Start through BOY.STR), the same screen
fills both 16:9 margins with the trees, ground and fence (`scratch/fan/t1c/sheet.png`). Widescreen elsewhere in
Tomba! 1 is tracked by `titles/tomba1/docs/project-state.md` S005.

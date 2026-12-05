---
id: 0106
title: Tomba 1 and 2 picker panels show black and the scea card
status: resolved
created: 2026-12-05
---

# 0106 — Tomba 1 and 2 picker panels show black and the scea card

User, 2026-11-12, Fedora (feedback report `20261112-110659-tomba-2-side-black-and-tomba-1-side-shows-scea-n`, Tomba!): the Tomba 2 panel is black and the Tomba 1 panel shows the SCEA card; neither shows its attract demo

## Reproduction

The report folders (`~/.config/psxport/bug-reports/20261112-110659-tomba-2-side-black-and-tomba-1-side-shows-scea-n` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (checked 2026-12-05). Owner: psxport's title selector (`slant-stage`), `game/core/entry/catalog.cpp`.

## Check on HEAD (2026-12-05)

The selector no longer runs live sessions in its panels: each panel is the title's own still title picture from the
player's disc (the static picker). `tomba2_port` with no arguments, hidden, 16:9: the Tomba! panel shows the TOMBA!
title screen in colour and the Tomba! 2 panel its title art in grey; neither is black or the SCEA card
(`scratch/fan/pk/sheet.png`). Neither title has a gameplay attract demo to show: Tomba! 1's attract loop is only the
intro movie and the title (`titles/tomba1/docs/project-state.md` S004).

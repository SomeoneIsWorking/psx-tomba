---
id: 0117
title: Item the pig carries is here without the pig
status: wontfix
created: 2026-12-05
---

# 0117 — Item the pig carries is here without the pig

User, 2026-11-21, Fedora (feedback report `20261121-104431-this-is-not-supposed-to-be-here-a-pig-carries-th`, Tomba!): "This is not supposed to be here, a pig carries this usually and when you disturb the pig, this item flies upwards"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261121-104431-this-is-not-supposed-to-be-here-a-pig-carries-th` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: duplicate of 0076 (closed 2026-11-26, retail behaviour).

Recorded twice: this report is the one 0076 records and closes. The basket's rest at the cliff foot is the game's own
floor stop in FUN_80116CC4 (tomba2-decomp `docs/notes/a00-pig-basket.md`).

---
id: 0149
title: Better fire is too narrow on the fire blobs when they flatten
status: resolved
created: 2026-12-22
---

# 0149 — Better fire is too narrow on the fire blobs when they flatten

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154954`, `20261220-210531`, `20261220-210550`. Each folder holds the state.

When a fire blob squashes down and widens, its flame stays a thin tongue in the middle. The width in the
`20261220-210531` report is the wanted one. Owner: `BetterFire` (plan 0077).

## Resolved 2026-12-22

The two reports with the good width show the original fire. The slime's flame (kind 0x203) is always the small cell at
0xA0 of its height, wider than tall, but `BetterFire::dress` drew it with the shape of every other flame, which
record.frag's `flameHeat` tapers to a point. It is now a `FlameShade::kPlume`, as wide as the cell.

Shown at `20261220-210550` and `20261218-154954`: the fire spans the flattened slime where a thin tongue stood on it, as
the original's does. Rows before, after, better fire off: `scratch/fire22/m550.jpg`, `m954.jpg`.

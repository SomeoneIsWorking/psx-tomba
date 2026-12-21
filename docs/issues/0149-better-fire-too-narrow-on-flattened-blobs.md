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

## Reopened and resolved 2026-12-22: a flat orange patch on the body

The plume left a flat orange patch on the slime that ended in a nearly straight line. The line is the top silhouette of
the slime's own body, there with better fire off too; the body is drawn before the flame and writes no depth, and the
quad's lower edge is below the line, so neither a depth test nor the quad cuts it. Cause: `record.frag:plumeHeat` kept its
core near full heat far up the flame (0.85 at 0.38 of the height, 0.73 at 0.54), where the game's cells have cooled to
0.52 and 0.30, so the added fire clipped to one flat colour over the red body. The plume now cools with height as the
eight cells do and is as hot across most of its width.

Shown at `20261220-210550`, presents 20, 23, 26 and 31, unscaled, before on the left: `scratch/fire22/m550_full.png`. The
patch is gone and licks and the body's shading show; the body's own outline is still visible through the fire, as in the
original. The slime on the pedestal (`20261220-210743`) is a tongue, not a plume, and has no such patch; the pillar beside
it is still a plume of the original's outline (`scratch/fire22/p743.jpg`).

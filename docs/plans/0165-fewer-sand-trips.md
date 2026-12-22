---
id: 0165
title: Fewer trips with the sand barrow
status: done
created: 2026-12-22
---

# 0165 — Fewer trips with the sand barrow

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-212937`. Each folder holds the state.

An optional convenience setting: the pit in the sorting room fills in fewer barrow trips.

Done 2026-12-22: "Sand pit fills in one trip" (`ModSettings::quickSandPit`, off by default). `SandPit`
(`game/object/sand_pit.h`) counts a poured load as the last of the three. From the report's state one load gives "You
need more sand!" with it off and "Hole completely filled!" with it on, and the event ends as retail ends it.

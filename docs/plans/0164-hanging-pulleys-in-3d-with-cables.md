---
id: 0164
title: Hanging pulleys in 3D, with cables to the ceiling
status: done
created: 2026-12-22
---

# 0164 — Hanging pulleys in 3D, with cables to the ceiling

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-210951`, `20261220-212336`. Each folder holds the state.

The mine's chain pulleys are flat and some hang in the air. Under 3D objects (0071) they become models, and each one
with nothing above it gets the cable that others in the same room already have, up to the ceiling.

Done 2026-12-22: `PulleyModel` (`game/render/pulley_model.h`) knows the pulleys by their records in the model drawer
`0x80132DC0` and draws strap, wheel and cable as solids; the pair placed without a cable gets one up to the ceiling.
Seen from both reports' states.

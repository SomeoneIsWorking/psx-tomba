---
id: 0088
title: Tomba! 2 does not play on the Ally
status: resolved
created: 2026-12-02
---

# 0088 — Tomba! 2 does not play on the Ally

User, 2026-12-02, about the Ally: Tomba 2 does not play on the Ally at all.

Expected: the Ally's Tomba! 2 shortcut opens the picker and the game plays.

Cause: the Ally's launcher (PaintedWall) is an AppImage and its children inherit its `APPDIR`. psxport's
`config.cpp` `Config::fromEnvironment` took any absolute `APPDIR` as our own package, so `play.sh`'s run entered
`~/.config/tomba2_port` as a packaged run, never read the install's `.env`, found no disc and refused MAIN.EXE.

Fix (psxport 3370adb5): `APPDIR` names our package only when it holds our executable. Shown 2026-12-02 on the Ally
through `play.sh` with a foreign `APPDIR`: `package=none`, both discs open, MAIN.EXE loads and the logo and opening
movies play.

## Resolution

psxport 3370adb5: `Config::fromEnvironment` takes an inherited `APPDIR` as our package only when it holds our executable.

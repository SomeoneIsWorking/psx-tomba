---
id: "0024"
title: The natives of a loaded code module were never bound
status: resolved
created: 2026-12-26
---

# 0024: The natives of a loaded code module were never bound

Seen: overhead rooms (2/0, 5/0, 8/0) black beside their map again at 16:9, and purple bars and holes at the sides of area 4's lake.

Cause: since 4e196832 `OverlayNatives::landed` called its helper `bind(installer, content)`. The installer is a `std::function`, so argument
lookup picked `std::bind`, which binds and calls nothing. `OverheadRoom`, `BackdropRing`, the sprite groups, `SavePages` and `TitleContinue`
were off after every normal load.

Fix: the helper is `installNatives`.

Seen 2026-12-26 at 16:9: 2/0 at both camera limits, 5/0, 8/0, 8/2, 4/0 and 4/2 filled to both sides; the load page asks "Choose a save" and loads it, and the title offers Continue,
which goes to the last save.

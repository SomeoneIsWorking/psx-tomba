---
id: 0162
title: The load screen pattern reaches the screen edges
status: done
created: 2026-12-22
---

# 0162 — The load screen pattern reaches the screen edges

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-210137`. Each folder holds the state.

The footprint pattern behind the memory card pages stops at the 4:3 picture. It repeats, so it continues to both edges
in widescreen.

Done 2026-12-22: `CardPagePattern` (`game/scene/card_page_pattern.h`) repeats the pattern's packets one span to each
side as host packets. Seen on the load page at 16:9, with the page's own pattern unchanged.

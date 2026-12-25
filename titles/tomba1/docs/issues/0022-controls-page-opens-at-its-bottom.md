---
id: "0022"
title: The Controls page opens at its bottom
status: resolved
created: 2026-12-25
---

# 0022: the Controls page opens at its bottom

Owner: `titles/tomba1/assets/menu/menu.rml` and psxport's menu page.

## Observed
In v0.4.0, Options, Controls opens scrolled to the end with "Speed up" selected, not with the first key at the top. Every key is reached by
going up, or by going down past the last row, but the player first sees the touch rows. Seen while filming the trailer (plan 0182), with a controller.

## Cause and fix
psxport took a page's rows level by level, so the key rows inside their block came after the page's own (psxport issue 0295). It now takes them from the top
of the page to its bottom. Seen: the page opens on Up.

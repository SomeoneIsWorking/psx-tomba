# 0022: the Controls page opens at its bottom

Status: open (2026-12-25). Owner: `titles/tomba1/assets/menu/menu.rml` and psxport's menu page.

## Observed
In v0.4.0, Options, Controls opens scrolled to the end with "Speed up" selected, not with the first key at the top. Every key is reached by
going up, or by going down past the last row, but the player first sees the touch rows. Seen while filming the trailer (plan 0182), with a controller.

## Cause
Not read in the code. This page writes its key rows (`key_bindings`) before its own rows, and Tomba! 2's, which opens at the top, after them:
the selection falls on the first row the document itself holds.

## Needed
The page opens on its first row, whichever kind it is.

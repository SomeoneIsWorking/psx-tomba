---
id: 0160
title: The icy cliff flickers badly in the snow area
status: resolved
created: 2026-12-22
---

# 0160 — The icy cliff flickers badly in the snow area

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-214247`. Each folder holds the state.

By the blue mine cart, the pale ice wall behind the snow flickers.

## Cause

The snow area fogs its scenery by palette: between the depth bands its ordering table copies another set of CLUT rows
from (640..880, 256) over the ones the polygons name at (752, 181), 17 bands in the report's frame, so one CLUT word
names up to ten palettes in a frame. psxport's `runtime/psx/present/record_cluts.cpp:RecordCluts::collect` kept one
palette for each CLUT word, the first the frame sampled, and gave it to every polygon of the in-between: each present
between two game frames drew the whole wall in one band's colours.

## Fix

`RecordCluts` names a palette by the row its entries came from, following the copies of the real frame and of the
in-between in draw order (`docs/presentation.md`, replay).

Checked 2026-12-22 from the report's state after the camera moved (standing still in the ice): before, the wall changed
on every second of 24 presents (212,800 of 576,000 sampled pixels against both neighbours); after, on none (480, the
snowfall).

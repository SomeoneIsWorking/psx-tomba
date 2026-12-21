---
id: 0154
title: Smooth geometry makes the mine gate flicker
status: resolved
created: 2026-12-22
---

# 0154 — Smooth geometry makes the mine gate flicker

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-211413`. Each folder holds the state.

With smooth geometry on, parts of the metal gate post by the chained man flicker. Owner: psxport smooth geometry
(psxport plan 0223).

## Cause

psxport `runtime/psx/gpu/record_smooth.cpp:RecordSmoothing::shapeEdge` curves an edge only one face holds outward on
screen or not at all: when either of its two control points fell inside the face, by however little, the whole edge
went straight. The gate beams' edges lie right at that limit, so the tiny differences between a real frame's vertices
and its in-between's flipped them between curved and straight on every present with the camera still.

## Fix

A control point inside goes back onto the edge's chord and the other keeps its place, so the curve changes by degrees
(psxport `docs/presentation.md`, Smooth geometry).

Checked 2026-12-22 from the report's state with smooth geometry on: over 12 presents with the camera still, the gate side of the
picture changed in 4109 pixels on every present before and in 2 after.

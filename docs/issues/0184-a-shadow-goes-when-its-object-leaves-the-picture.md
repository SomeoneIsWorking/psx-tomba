---
id: 0184
title: A shadow goes when its object leaves the picture
status: resolved
symptom: on the seaside field a shadow on the grass vanishes while its ground is still in view, seen in the trailer at 0:13
tags: shadows,culling
created: 2026-12-25
---

# 0184 — A shadow goes when its object leaves the picture

User report, 2026-12-25, on the published trailer: by the barrel at the lower left, a dark shape on the grass disappears although that
grass stays on the screen. The user suspects that the object casting it is no longer drawn.

## Cause

An object cast only when it was drawn: `Render::cmdListDispatch` places each render record as it dispatches it, and the game's view cull
(`Cull::decide`) leaves an object out as soon as it stands beside, behind or too close to the camera. Its shadow went in the same frame,
with the ground under it still in view.

## Fix

`Cull` keeps the objects it left out for the view (`Cull::outsideView`, not the ones past their far limit), and `SunShadows::scene` lets
them cast too (`ShadowCasters::addOutsideView`): each render record at its world matrix. Only an object of a kind this area has already
drawn from render records counts, because other kinds keep other things in those fields.

An object left out by the draw distance still drops its shadow with itself: both go together, far away.

## Shown

The trailer's seaside shot filmed with the old and the new build: the shadows on the grass by the barrel and under the swing stay until
their ground has left the picture.

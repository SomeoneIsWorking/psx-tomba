---
id: 0184
title: A shadow goes when its object leaves the picture
status: open
symptom: on the seaside field a shadow on the grass vanishes while its ground is still in view, seen in the trailer at 0:13
tags: shadows,culling
created: 2026-12-25
---

# 0184 — A shadow goes when its object leaves the picture

User report, 2026-12-25, on the published trailer: by the barrel at the lower left, a dark shape on the grass disappears although that
grass stays on the screen. The user suspects that the object casting it is no longer drawn.

## Cause, by the code

The ground map casts whole (`ShadowCasters::world`), but an object casts only when it is drawn: `Render::cmdListDispatch`
(`game/render/perobj_dispatch.cpp`) calls `ShadowCasters::place` for each render record as it dispatches it. An object the game skips
because it stands outside the view is never placed, and its shadow goes with it. Not measured yet: which object it is here, and
which test skips it.

## Direction

- Place the casters from the area's object list instead of from the draw, before it: every object with a geometry block whose
  shadow can reach the view. An object the game hides or has removed (its own state, not the view) must still cast none.
- An object skipped for the view may also stop updating its matrix. Read whether its record (+0x18, +0x2C) stays current; if
  not, keep its last placing while it stands still.
- The far clip of the draw distance is the same question: a caster that ends there may drop its shadow in view.
- Casters off the screen cost shadow-map work, so bound them by the light camera's box.

## Done when

In the same place in the seaside area the shadow stays until its ground has left the picture, also with a moving object (the
pigs, the swing), and no shadow is left behind by an object that is gone. The trailer's shot can be filmed again after that.

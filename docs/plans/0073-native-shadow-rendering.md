# 0073 — Native shadow rendering

User, 2026-12-03, Fedora: a more efficient renderer is possible: zelda3d-revamped added
native rendering to draw grass efficiently, with rendering tricks, and shadows can be
done the same way, since PSX limits need not apply.

The sun shadows (plan 0069) are drawn by the host renderer the cheapest way it can, not the way the PSX would, with
whatever rendering tricks keep them cheap (z3d-mods' lawn grass, `f2f9e77`, is the model: the app's renderer draws it
directly). Measured on both sides with psxport plan 0218.

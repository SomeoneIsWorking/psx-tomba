# 0084 — Objects in view are unloaded

Status: open, partly built (reported 2026-11-29, Ally). Owner: `game/render/cull.cpp` `Cull::farLimit` for the cull; the marked objects not yet traced.

## Reported
"I'm not sure if we should change this but the objects here are unloaded like this, I think we should" (the
summary ends there). User, 2026-12-01, how it ends: "I think we should change it so they are always loaded
when in view. This also applies to some other things but not everything otherwise for example the initial area keeps
loaded even when near the end because it is technically in view but it is also very far away" — marked x 12–42 %, y 4–44 %, the upper cliffs past the rope bridge. Report
`~/.config/tomba2/bug-reports/20261129-104054-i-m-not-sure-if-we-should-change-this-but-the-ob` (copied from the Ally; pad frame 20873).

## Findings (2026-12-01)
At the report's state the object cull (FUN_8007712C, state 0, "other" class: near 512, far 6145) drops nodes in view
(cone quotient 812-1012) at distances 8400-12200. A Draw Distance setting now grows the far limits (project-state
"Draw distance"); at 100 % a chest past the waterfall appears, but nothing changes in the marked cliffs (x 12-42 %,
y 4-44 %), so those objects go by another owner, likely despawning by distance (Spawn_despawn FUN_8007A624, called
from each behaviour). The pad recording comes from the Ally build and does not replay here.

## Next
Name the objects the marked cliffs should show (from the user, or by walking there from the state through a warp),
then find what removes them.

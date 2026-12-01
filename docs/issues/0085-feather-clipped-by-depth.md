# 0085 — The feather in the waterfall alcove is cut off by depth

Status: open (reported 2026-12-01, Fedora session, from the 0083 comparison). Owner: `Render::billboardEmit` depth (game/render/perobj_billboard.cpp).

## Reported
User, 2026-12-01, on the 0083 fix's before/after crop (`scratch/repro/c0083on/cmp.png`, report
`~/.config/tomba2/bug-reports/20261129-103812-gem-rendering-behind-wall`, present 7): the feather is not fully visible
now, which is expected but should still be fixed.

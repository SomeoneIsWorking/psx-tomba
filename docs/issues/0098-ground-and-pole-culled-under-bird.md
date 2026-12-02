# 0098 — Ground and pole culled under a bird

User, 2026-12-02, Ally (report `20261202-142501`, pad frame 26158): the bird shows but its ground and pole are culled.

Marked: the right edge of the screen: the bird is drawn, the ground below it and the pole between are not.

## Investigation (2026-12-02)
Reproduced from the report's state (`scratch/i0098/a.png`): the far island's ground, drawn by A00's
`0x801401B8` (from `0x8003D0BC`), stops near native x 418 of the 428-column draw window, and nothing is drawn under
the bird (node `0x800EC9E0`, `id_routed_dispatch`, at 14592, -2784, 576). Ruled out: the ground gather's triangle
(deepened by the draw distance, then widened 3x, no change; 105 of 254 cells), the cells' visibility mask
(`FUN_8013FAE0`, region 2: cells x 21-24, z 0-3 pass), and the only other object near the bird (`0x800EF9D4`, type 0,
drawn directly). Next: what `0x801401B8`'s caller drops per cell at the right edge.

# 0095 — Green ledge has no ground collision

User, 2026-12-02, Ally (report `20261202-142045`, pad frame 21545): "this green part has no ground collision".

Marked: the grass ledge at the cliff edge left of Tomba, by the sea (the same place as 0091).

## Finding (2026-12-03)

Retail. Walking left from the report state stops Tomba at the fence end (x 3336) with `SOLID_OBJECTS` on and off,
so the stop is A00's own path end, not a port mod. The grass beyond is scenery off the path, and the 4:3 device
render of the same frame shows it too. Making it walkable means extending the area's path: a design change that
waits on the user.

## User direction (2026-12-03)

User, 2026-12-03 (device not named): "Fence should block tomba yes, in the vanilla game there is also a invisible
wall on top of the fence which I think you removed (which is good). So if you remove the invisible wall then fence
can still block and we just jump over the fence".

So: the fence keeps blocking a walk, the invisible wall above it stays gone, Tomba can jump over the fence, and the
green ledge beyond it gets ground to land and walk on.

User, 2026-12-03 (device not named), on "Making it walkable would be a design change; say if you want it": "There is
visible geometry there, it's a no brainier that it should behave as geometry if we are actually making that part
accessible". So the ledge's drawn ground is its floor: Tomba lands and walks on it where it is drawn.

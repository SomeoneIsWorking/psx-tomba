# 0019: An event title's letter tiles start inside the widened picture

Status: fixed (2026-12-22). Owner: `titles/tomba1/game/render/event_title.h`.

## Reported
`20261216-183008` (build 50b8ee28): in widescreen the letter tiles of "Beginner's Dwarf Language" appear on the screen
near its right edge and fly in from there; they should start outside the picture.

## Cause
`spawnEventTitle` `0x8001E3EC` starts every tile at column 340 (180 from the centre, `0x800774F2`), 20 past the
320-column picture. A 16:9 canvas reaches column 374. The tile's step `0x8002DEC4` takes its speed from the distance to
its place over 30 frames, so a further start lands at the same time.

## Fix
`EventTitle` starts a tile that comes in from the right past the widened picture's edge.

## Shown
The title spawned in area 1/0 and filmed every second tick: the old build holds an "e" tile inside the picture before it
flies, the new one shows no tile until they enter from the edge, and the title lands in its place.

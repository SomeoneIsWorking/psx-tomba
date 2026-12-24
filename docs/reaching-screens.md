# Reaching a screen

How an agent gets the running port to a given screen, hidden and silent. Runs set `PSXPORT_SHOW_WINDOW=0`,
`PSXPORT_NOAUDIO=1`, `PSXPORT_NOPACE=1`, `PSXPORT_PRESENT_SINK=3840x2160`, their own `PSXPORT_SETTINGS` and
`PSXPORT_CARD` under `scratch/`, and `PSXPORT_DEBUG_SERVER=<port>` for the control channel (POST a command to
`http://127.0.0.1:<port>/command`; `help` lists them).

## From a bug report

`PSXPORT_LOAD_STATE=<report>/state.bin` with a copy of `<report>/memcard.mcr` as the card starts at the report's
frame. Reports live in `~/.config/tomba2/bug-reports/`; a run that may save one sets `XDG_CONFIG_HOME` under
`scratch/` so the player's folder is untouched.

## Field places

In a running field, `warp <area>/<entry>` (`warp` alone lists the places) arrives through the game's own area change
(`game/core/debug/dev_warp.cpp`). `spot <area> <entry> <sector> <x y z>` spawns Tomba at a point.
`room <key>` asks for the swap through the door node with that key (+3) as a script does (0x800BF818 = 5); from inside
that room it asks to leave (6). It does not yet place Tomba or the room's draw as the scripts do (issue 0128).
`flag set <index> <value>` writes a scene flag; a negative index reaches the area events' progress bytes below the
table as scripts do (A05's Charles room: `warp 5/0`, `flag set -152 255`, `flag set -151 0`, `room 7`). A01 entry 4,
in the trolley room, needs `flag set 71 3` before `warp 1/4`, as the trolley ride leaves it, or Tomba stays held.
`warp 3/0` starts the mine cart ride; `press x` holds the brake, which passes every bend, but the gaps in the track at
0'57" and 1'27" need the brake off about 7 and 4 seconds before them.
`boss <n>` (0 Flame to 5 Last) sets the arena's intro-seen bit and warps to area 10 + n, entry 0, so the
Evil Pig fight is running when the area has loaded.

## The title menu and the opening

The boot plays the intro movie and then cycles the title menu, attract demos and the movie. Unpaced, the menu's
idle timer (about 450 frames) runs out in seconds, so drive it paused: `pause`, then `tap start` and `step 90`
from the movie or a demo until `pshot` shows the menu. With an empty card New Game is the top item, and `tap start`
there starts the opening: the story cards, Tomba's jump from the cliff, then the fisherman's shore (the shore sea,
`external/tomba2-decomp/docs/notes/a00-sea-and-water.md`) about 1100 frames after New Game. Save a state there with
`state save <path>` and load it with `state load <path>` to come back without replaying.

## Looking at what is drawn

- `pshot <path>`: the presented picture as the player sees it.
- `otattr packets`: this frame's ordering-table packets in draw order; `otattr watch <addr> <len>`, `step 1`, then
  `otattr who <addr>` names the function that wrote a packet.
- `vramraw <path>`: raw 16-bit VRAM, to read a texture page through its CLUT.
- `dumpram <path>`: main RAM, to read records such as the ground lists' world vertices.

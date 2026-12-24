# Codemap — Tomba! 1 (`SCUS_942.36`)

Where Tomba! 1's code lives. It reuses only psxport's executor and services; no Tomba! 2 address,
owner or render policy crosses into `titles/tomba1/`. The product catalog is root `docs/codemap.md`;
feature chains are root `docs/features.md`.

Frame loop: owned. `tomba1::FrameDriver` runs the guest task pass and delivers the frame's requested fields `0x1F8001EA`; no guest VSync wait runs.

## Owners

| owner | path | owns |
|---|---|---|
| `tomba1::identity` | `titles/tomba1/game/core/entry/identity.h` | Size, SHA-256, PS-X EXE header and disc facts from `titles/tomba1/executable.json`; the host extracts the executable to `scratch/bin/tomba1/` |
| `tomba1::Runtime` | `titles/tomba1/game/core/entry/runtime.h` | The `GameRuntime`: stock VSync, libcd, libgte and pad buffers, the native overrides, session, frame driver, Record path, widescreen policy, the user-data folder `tomba1` (card and bug reports); the displayed height, 224 lines; the only headers `tomba1_runtime` exports |
| `Context` | `titles/tomba1/game/core/state/context.h` | Per-Game title state: the task slots |
| `PadMode` | `titles/tomba1/game/core/input/pad_mode.h` | The pad kind answered (`Runtime::padAnswer`), in the host's packet and on the controller port: a digital pad while the d-pad is used and the left stick rests, analog once the stick moves, since the analog decoder `0x800288C4` drops the d-pad |
| `keyLayout`, `touchLayout` | `titles/tomba1/game/core/input/controls.h` | The actions with their keys, controller buttons and touch buttons (`titles/tomba1/docs/controls.md`, plan 0178); `PadMode` also gives Talk a press of its own while Dash is held |
| `OptionsMenu` | `titles/tomba1/game/core/menu/options_menu.h` | Opens the port's menu (`titles/tomba1/assets/menu/`, its pictures drawn by `tools/art/tomba1_menu.py`) from OPTIONS on the title and from an Options row in the pause menu (`0x8001D6C0`, drawn by `0x8004F5A4`); the title's idle timer waits meanwhile (plan 0173) |
| `TitleState` | `titles/tomba1/game/core/state/title_state.h` | The save-state section: the task slots; a quick save is taken in the field only (`inField`) |
| `OverlayNatives` | `titles/tomba1/game/core/entry/overlay_natives.h` | The natives of the code module at `0x800E7388`, bound at its read and again after a loaded state |
| `GameOptions` | `titles/tomba1/game/core/menu/game_options.h` | Message speed and speakers as settings of the port's menu, written to the guest's bytes at each frame start |
| `runNativeBootPrefix` | `titles/tomba1/game/core/boot/native_boot.h` | The finite boot prefix up to retail main's outer loop |
| `initializeSynchronousCd`, CD overrides | `titles/tomba1/game/core/boot/cd_native_startup.h` | CD startup and the CdControl/CdControlF/CdSync/CdReady overrides over `StockLibcd`, and where libcd keeps its last command and drive status (psxport issue 0272) |
| `bindTitleLibraryOwners` | `titles/tomba1/game/core/boot/sync_native.h` | The stock library bindings, the DMACallback entry (prior pointer and DICR write) and the GPU timeout leaves |
| `tomba1::FrameDriver` | `titles/tomba1/game/core/frame/frame_driver.h` | One field: the scheduled tasks and the disc loader's remaining steps, the measured VBlank delivery, one presentation fence |
| `ScreenSkip` | `titles/tomba1/game/core/frame/screen_skip.h` | Before the task pass, each input-less screen through its own terminal: Start or Cross ends the SCEA card (`0x800191E0` state 0xB), the logo movie (stream 0x15, stop request `0x1F8001D3`) and the logo hold (`0x80019844` state 0); Start ends the life-lost respawn hold (machine 0 `0x8001B0A4` state 6) at its countdown `+0x5E` |
| `StreamFieldTurn` | `titles/tomba1/game/core/frame/stream_field_turn.h` | Per field during a continuous stream: SPU/XA advanced once, then the paced CD pump |
| `SaveFile` | `titles/tomba1/game/core/save/save_file.h` | The card save `BASCUS-94236TOMBA-NN`: the 0xC00 bytes DSPSUB2's `func_800E954C` builds (title with its digits, icon, GAME at +0x200, the XOR at +0xBFF), built natively with the title and icon read from the disc's DSPSUB2; its load into GAME as `memCardFileListStep` does; the newest file through `CardAutosave::newest` |
| `AreaAutosave` | `titles/tomba1/game/core/save/area_autosave.h` | After the task pass: each arrival through the transition machine 7 (a door or the warp) writes `SaveFile` to the autosave's own card file (`CardAutosave::slot`), kept with its backups (`CardAutosave::kept`) |
| `TitleContinue` | `titles/tomba1/game/core/save/title_continue.h` | CONTINUE first and selected in the title menu when the card holds a save: left and right taken after `updatePadInput` (`0x800223E0`), the carousel `0x800E8E78` drawn with CONTINUE's run before retail's words (OPTSUB00 by content identity), CONTINUE started as LOAD GAME and its load taken at `gameLoadSaveState` state 0 before the tasks run |
| `tomba1::DebugMenu` | `titles/tomba1/game/core/debug/debug_menu.h` | The title debug menu (psxport `TitleDebugMenu`): the warp catalogue `warp <area>/<section>` and `lose-life` |
| `tomba1::DevWarp` | `titles/tomba1/game/core/debug/dev_warp.h` | The warp arrival: armed by `DebugMenu`, applied by `FrameDriver::stepFrame` before the tasks run, through the door's own transition (machine 7), from any machine a door leaves (1, 2, 4..6) in its ticking state |
| `tomba1::DevCameraLimit` | `titles/tomba1/game/core/debug/dev_camera_limit.h` | `camera-limit` (left, right or off): armed by `DebugMenu`, applied by `FrameDriver::stepFrame` each frame as the camera x and its x bounds held at the section's limit from `SECTION_CAMERA_BOUNDS` `0x8007B680`, so the follow `0x8002A798` clamps there; for looking at a room's ends |
| `tomba1::DevLifeLoss` | `titles/tomba1/game/core/debug/dev_life_loss.h` | `lose-life`: armed by `DebugMenu`, applied by `FrameDriver::stepFrame` before the tasks run as a hit worth the player's whole vitality, written as the game's damage sites write one (`decreaseObjectTimer` `0x800505B0`, hurt mode 2 step 0), from the field machine 1 state 1 with the player free (active 1) |
| `DiscLoader` | `titles/tomba1/game/core/task/disc_loader.h` | The loader task `0x80021340` (slot 2): after the flip `0x80016940`, its one-field drive sleeps and its unpack's budget exits are run through until it exits or stalls |
| `GuestTaskSlots` | `titles/tomba1/game/core/task/guest_task_slots.h` | The three-record task table, the guest's start/yield/restart leaves, the bounded resume of a budget exit across fields |
| `MeshChunk`, `installMeshDraw` | `titles/tomba1/game/render/mesh_chunk.h`, `mesh_draw.h` | The world-mesh submitters as native overrides: the twelve chunk kinds (`0x80024CFC`..`0x800263F0`) and the drawers `0x80026694`, `0x80026E48`, `0x80027600`, `0x800279E8`; each culls through `psx::present::ScreenCull` over the record canvas's columns at 224 rows |
| `installSpriteParts` | `titles/tomba1/game/render/sprite_parts.h` | The entity sprite drawers as native overrides: plain `0x800487A4`, scaled `0x80048BF0`, rotated `0x80049134`, rotated and scaled `0x80049994`, screen-space `0x8004BAF0`, the model quad `0x8004AA70` and the overlays' four-corner quad test `0x80045AF8`; each part is a raw-textured quad around the entity's anchor (RTPS, or its own x/y for screen-space), culled through `psx::present::ScreenCull` over the record canvas; and the 2D pool's kind-1 drawer `0x8004DFA0` through `SpriteFrame` |
| `SpriteFrame` | `titles/tomba1/game/render/sprite_frame.h` | An entity's frame as raw sprites (SPRT) between two draw-mode packets, the part rule `0x8004DFA0` and area 4's group share, culled over the record canvas at 241 rows; a copy the guest never draws writes only the parts it keeps |
| `AreaModelBlocks`, `AreaModelList` | `titles/tomba1/game/render/area_model_blocks.h` | The area model link `0x8002DA2C` through its original, then each listed run of room-model blocks grown by the drawn margins, so the room model reaches the widened canvas (issue 0016); `AreaModelList` reads and appends the draw list `0x800B00F8` |
| `AreaModelEnds` | `titles/tomba1/game/render/area_model_ends.h` | A room model's end carried on past its first or last block under a widening: one extra block in the model's own format, built once per model and end from the end's outward free edges with their own texture tiling, held in the title data window and listed with the end's four outermost blocks; enabled per room and end (issue 0017, after Tombi-Decomp's `ws_edge.c`) |
| `ObjectCull` | `titles/tomba1/game/render/object_cull.h` | The object culls `0x80022C08`, `0x80022D3C` and `0x80022E44` through their originals with the margin grown by the drawn picture's margin, so an object whose sprite reaches the widened canvas is listed, drawn and updated as at 4:3 |
| `installHudAnchor` | `titles/tomba1/game/render/hud_anchor.h` | The HUD pass's element drawers (`0x8004E590`, `0x8004E714`, `0x8004E900`, `0x8004EB10`, `0x8004ED80`) through their originals, their packets moved by host packets to the drawn picture's edge on the side of column 160 they cover; an element across it stays |
| `installLoadingCard` | `titles/tomba1/game/render/loading_card.h` | The loading card `0x80023CE0` through its original, its tile board continued over the canvas as host packets after its draw mode |
| `sext8`, `sext16` | `titles/tomba1/game/render/guest_signed.h` | Guest bytes and halfwords as `lb`/`lh` load them |
| `installOverlaySpriteGroups` | `titles/tomba1/game/render/overlay_sprite_groups.h` | The area overlays' screen-space sprite-group drawers as native overrides, bound by `Runtime::stockCdReadLanded` when the overlay's content identity lands: area 4's two-frame group `0x8011DA28` through `SpriteFrame` |
| `BackdropRing` | `titles/tomba1/game/render/backdrop_ring.h` | Area 4's backdrop ring: the column update `0x8011C894` (type 9 in the 2D pool `0x800A3D08`, ten 0x6C-byte slots) natively, its ring rule (phase = (home - camera) / 4 mod 512, placed at u or u - 512, hidden for 384..448), and the ring positions beyond the picture the area 4 group drawer adds at the canvas |
| `PaintedRoomProjection` | `titles/tomba1/game/render/painted_room.h` | The title's `GuestWidescreenProjection`: a painted room's picture columns beyond the buffer (kind-3 block-map scrollers of the area 2 and 5 overlays, kind-2 lists of `0x8004E244`), a side whose picture runs short giving its columns to the other, and none while a card page shows |
| `OverheadRoom` | `titles/tomba1/game/render/overhead_room.h` | The overhead rooms of the area 2 and 5 overlays under a widening: their block map's columns past the 4:3 frame as host packets, and their objects drawn out to the picture's edges; installed with the overlay |
| `EventTitle` | `titles/tomba1/game/render/event_title.h` | The event title's letter tiles, step `0x8002DEC4`: a tile that comes in from the right starts past the widened picture's edge |
| `SavePages` | `titles/tomba1/game/core/save/save_pages.h` | DSPSUB2's save and load pages without the memory card (plan 0168): the slot page, checks and single-answer questions passed for the player, the list newest first, the words about saves |
| `cardPageShown` | `titles/tomba1/game/render/card_pages.h` | Whether a memory card page (DSPSUB2, Save from the field, Load from the title and pause menu) holds the code slot `0x800E7388`, by its content identity |
| `PacketPool` | `titles/tomba1/game/render/packet_pool.h` | The two 0xC000-byte packet passes from `0x800B3188` behind the cursor `0x1F800164`; a native packet that would pass its pass's end aborts; `passBytes` is what the frame driver logs per pass |
| build | `titles/tomba1/cmake/runtime.cmake` | The `tomba1_runtime` library linked into `tomba2_port` |

## Where new work goes

- A Tomba! 1 guest address, boot, frame, CD or DMA rule → the smallest owner under `titles/tomba1/game/core/`.
- Visibility or 2D layout for widescreen → `titles/tomba1/game/render/`.
- Per-Game title state → `Context`.
- Tomba! 1 is native 60 fps: no producers, interpolation or 60 fps option.

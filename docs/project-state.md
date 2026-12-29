# Project state

Epic intent is in `project-goals.md`, migration order in `migration.md`, atomic work in `issues/`,
placement in `codemap.md`, and which reverse-engineering steps are ground-truth-ready and which are not
in `re-frontier.md`.

## Comparison baseline

The baseline is the unmodified PlayStation releases of *Tomba!* and *Tomba! 2*, and this repository's
pre-migration native/offline-translated hybrid. Every user-visible delta from that baseline is one of
the capability rows below:

- Widescreen: S005 (Tomba! 2), S011 (Tomba! 1).
- 60 fps interpolation: S006 (Tomba! 2 only; Tomba! 1 is widescreen-only, S013).
- Loading removal: S023 (Tomba! 2), S024 (Tomba! 1).
- Picture: S004. Tomba! 2 presents the guest's own GP0 output (the `record` path, recorded per frame;
  `renderpath device` is Beetle's GPU). The display-time native renderer and the producer layer are deleted;
  widescreen draws a wider canvas (S005) and 60 fps replays the guest's draw section (S006).
- Startup: one `tomba2_port` binary and `./run.sh` start both titles through psxport's multi-title host
  with an in-window picker (S026); the separate Tomba! 1 binary and its launcher are gone.
- Platforms: Linux x86-64 (S019); Windows, macOS and Android are missing (S020-S022).

## Current focus

S023 — Tomba! 2 loads complete without loading-only waits or presentation, then S005's remaining 4:3 culls
and 2D layout.

## Capability inventory

| ID | Capability or outcome | State | Factual dependency | Goals |
|---|---|---|---|---|
| S001 | Tomba! 2 reaches representative gameplay as a native/Lightrec product | blocked | — | G001 |
| S002 | Tomba! 2 behaviour compared independently against the original | partial | — | G001 |
| S003 | Tomba! 2 game behaviour owned by readable native subsystems | partial | — | G001 |
| S004 | Tomba! 2 picture produced completely from game-owned scene state | partial | — | G002 |
| S005 | Tomba! 2 true widescreen covers world visibility and 2D layout | partial | — | G002 |
| S006 | Tomba! 2 interpolation covers moving camera, objects and effects | partial | — | G002 |
| S007 | Tomba! 2 accepts native player input through representative gameplay | partial | — | G001 |
| S008 | Tomba! 1 selected executable and disc provenance established | verified | — | G003 |
| S009 | Tomba! 1 identity, isolation and independent startup evidence exist | verified | — | G003 |
| S010 | Tomba! 1 reaches representative gameplay as a native/Lightrec product | blocked | — | G003 |
| S011 | Tomba! 1 true widescreen works in the actual product | partial | — | G004 |
| S012 | Tomba! 1 and Tomba! 2 game-engine implementations are isolated | verified | — | G003 |
| S013 | Tomba! 1 exposes widescreen only, no unrelated enhancement modes | verified | — | G004 |
| S014 | Tomba! 2 sound effects and music work throughout the game | partial | — | G001 |
| S015 | Tomba! 2 saves, reloads and survives a full restart | verified | — | G001 |
| S016 | Tomba! 2 movies play correctly | partial | — | G001 |
| S017 | Tomba! 2 area and scene transitions work throughout the game | partial | — | G001 |
| S018 | Both titles removed their offline guest-source product paths | verified | — | G001, G003 |
| S019 | Linux x86-64 asset-free native/Lightrec CI builds and tests the repository | verified | — | — |
| S020 | Windows x86-64 native/Lightrec CI builds and tests the repository | missing | — | — |
| S021 | macOS x86-64 and arm64 native/Lightrec CI builds and tests the repository | missing | — | — |
| S022 | Android arm64-v8a native/Lightrec CI assembles and tests the repository | missing | — | — |
| S023 | Tomba! 2 loads complete without loading-only waits or presentation | partial | — | G005 |
| S024 | Tomba! 1 loads complete without loading-only waits or presentation | partial | — | G005 |
| S025 | Tomba! 2 files in-app bug reports (B key) with a replayable reproduction | partial | — | — |
| S026 | Tomba runs through psxport's multi-title host and in-window picker | partial | — | — |
| S027 | Tomba! 2 pit void-out mod: a pit falls "into the pit like normal then void out instead of game over" (setting, default off) | verified | — | — |
| S028 | Tomba! 2 autosave and title Continue | verified | — | G008 |
| S029 | Tomba! 2 better water (setting, default off) | partial | — | G006 |
| S030 | Tomba! 2 better fire (setting, default off) | partial | — | G007 |
| S031 | Tomba! 2's own pause menu and Options pages carry the port's rows | partial | — | — |
| S032 | Tomba! 2 boss fights you fight (setting, default off) | verified | — | G009 |
| S034 | Tomba! 2 downward and diagonal-down attacks (setting, default off) | verified | — | G010 |
| S035 | Tomba! 2's own settings menu, with a page per topic (`assets/menu/`) | partial: the one Options screen, from the title and the pause menu (plan 0078); Vibration has no row yet | — | — |
| S036 | Tomba! 2 abilities chosen per action from the suits found (plan 0063, default As worn) | partial: the menu and the Items tab are shown; the jump and stomp choices are shown in play (0169); a talk under Speak is not seen yet | — | — |
| S037 | Quick save and quick load, in both games | verified: in play, from another area, over the pause menu and from the title (plan 0180) | — | — |
| S038 | Tomba! 1's own settings menu (`titles/tomba1/assets/menu/`) | verified: from the title, the pause menu and Esc (plan 0173) | — | — |
| S039 | One way into the menus: Esc pauses, closes the pause menu and goes back a page in both games; movies and boot cards are skipped with Esc, Enter or Space; the port's menu opens from OPTIONS, with Game speed under Gameplay | verified: seen in play in both (psxport plan 0310, 2026-12-26) | — | G001 |
| S040 | Presets in the options: Vanilla, Modern, Reimagined in Tomba! 2, Vanilla and Modern in Tomba! 1 (psxport plan 0311) | partial: seen in Tomba! 2 at one spot in the village and one in the mine, and in Tomba! 1's menu (2026-12-30); Better lava joins when built; the user has not seen it yet | — | — |

### S001 — Tomba! 2 reaches representative gameplay as a native/Lightrec product

Blocker: Headless `newgame` runs 3000 frames through the intro and the seaside field with zero faults and zero Lightrec fallback, past the village-vista packet-pool overrun that cull limits wider than the guest's caused; representative gameplay unverified.

### S002 — Tomba! 2 behaviour compared independently against the original

Gap: The free-roam picture matches the console reference at zero shift (`tools/picture_oracle.py`, 2026-11-12); behaviour past free roam is not compared.

### S003 — Tomba! 2 game behaviour owned by readable native subsystems

Gap: Native owners exist across `game/`; 42 declared-at-overlay-address overrides that never installed are fixed and refused by abort (issue 0015, closed).

### S004 — Tomba! 2 picture produced completely from game-owned scene state

Gap: The picture is the guest's GP0 output; guest-time native ports write the render walk, per-object, billboard, overlay, HUD and UI packets (`codemap.md`, `game/render/`, `game/ui/`, `draw-emitters.md`), and guest bodies write the rest. Screen fades are the native fade leaf `FUN_8007E9C8` (`ScreenFade::draw`). At free roam the picture matches the Beetle console reference at zero shift, 5.8% of pixels a different colour, spread over the frame (`tools/picture_oracle.py`, 4:3, 2026-11-12); later screens are not compared.

### S005 — Tomba! 2 true widescreen covers world visibility and 2D layout

Gap: The record path draws a [-M, 320 + M) canvas (`wide_window::drawWindow`); letterbox bars, screen fades, the sky tile grids and every native X gate cover it (`Visibility`), and 4:3 keeps the guest's [0, 320). Native model emitters (`draw-emitters.md`) cull over the draw window. The per-object cone cull (`Cull::wideConeThreshold`, FUN_8007712C and FUN_8002B278) widens with the canvas, so margin objects are kept, drawn and simulated; 4:3 is byte-identical (2026-11-12, `scratch/cull1/ba_sheet.png`: the village's Koma pig and the waterfall path's enemy appear in the 16:9 and 21:9 right margins). A0K's two pairs are native (`kA0kCue`, `kA0kDistance`): at `warp 20/4` (the Mouse Village minigame) the 16:9 floor reaches both margins where its end records were dropped, the near-black share of the margins over the floor rows falls from 0.49 to 0.28 (the rest is the floor's own distance cue), 4:3 is byte-identical in two frames, and the override differential matches memory and GTE state on every sampled call (9086 and 55248 calls; only the dead v1 differs) (2026-11-14, `scratch/s005e/a0k_margin_sheet.png`). A04's pair 0x801175FC/0x801178A0 (area event bit 4 of 0x800BFE56) and A05's 0x8013484C/0x80134B74 (0x800E7EAA >= 12, or bit 0x20 of its record's +0x5E6) are native and cull over the draw window: at 16:9 the rooms at `warp 5/0` to `5/6` fill both sides (2026-12-29, issue 0194). SOP's effect 0x8010BF54 runs through the narration and draws through `PackedMesh`, which has no screen cull, and A01's drawer 0x80132DC0 has no screen test of its own. A04 0x8013D0F8/0x8013D568, A07 0x8012DBB4/0x8012DE60 and A0G 0x8010C3A4/0x8010C664 are never called (`draw-emitters.md`). 2D layout at 16:9 and 21:9 (2026-11-12, `scratch/s005/`): the Start page sits at its 4:3 place over a widened field; the HUD draw FUN_80025D98's foot gauge (FUN_80025744, from (32, 200)) and vitality gauge (FUN_80025934) move to the drawn picture's left edge and the item strip (FUN_80025B78, centred on column 160) stays (`GuestUiDraws`, psxport `anchorHudElement`; 2026-11-17, area 0 after the water fall `spot 0 0 22 14592 -300 9280`: the pie whole at the 16:9 left edge in every sampled present with fps60 on, `scratch/wsgap/hud_after_sheet.png`; before above and after below in `hud_before_after_crop.png`, 4:3 `hud_43_s8.png`; the foot gauge is drawn only while the AP gauge FUN_80026100 raises its flag and is not sampled); the items page's parchment is centred over black, as at 4:3; the options page's gradient backdrop (`OptionsPage::pushBackdrop`, FUN_8007FC24) spans the draw window. The Event, Status and Help tabs and the card Load page sit at their 4:3 size and place over black, their ink within 4 sink px of the 4:3 frame's (2026-11-14, `scratch/i0070/tb_sheet.png`, `pg_sheet.png`); at 16:9 the opening's dialog box and the Start page sit at their 4:3 place, and the options page with its Messages, Sound, Screen adjust and Controls pages keeps its ink within 4 sink px of the 4:3 frame's over a backdrop spanning the draw window; Screen adjust's field fills both margins (2026-11-14, `scratch/s005e/dialog_options_sheet.png`, `ui4_sheet_1.png`). Crop widescreen (`PSXPORT_WIDESCREEN=1`) shows the packets of the `uiDraw` natives at their 4:3 size and place over the cropped field (`CropLayers`): the narration crawl, the dialog boxes and speech bubbles, the HUD vitality gauge and item strip, and the pause menu are whole and steady across in-betweens, and guest RAM equals a 4:3 run at play and pause (2026-11-13, `scratch/t2crop/`). The other pages under crop are not checked. Area 16 (one entry) draws both 16:9 margins with no wedge at `warp 16/0` (2026-11-14, `scratch/i0070/g16_sheet.png`). Area 5's wedges were A05's fogged pair 0x8013AC90/0x8013AF0C, now `FogModelEmitter::kA05`: at `warp 5/0` the near-black share of the 16:9 margins falls from 0.36 to 0.05 with the wall and counter drawn through them, and 4:3 is byte-identical (2026-11-14, `scratch/s023b/a05_wedge_sheet.png`). The ending's backdrop (A0L FUN_8010BE30: the day and dusk band skies and the tiled sky and sea) is `TileGridLayer::emitA0l` over the draw window: at `warp 21/0`, `21/4` and `21/5` both 16:9 margins fill, and 4:3 and A0E's arena are byte-identical to the build before, two runs each (issue 0133, 2026-12-09, `scratch/tombascan/fix_before_after.png`). A02's and A07's area map and marker (`AreaMap`) move to the drawn picture's right edge as the vitality gauge moves to the left (`GuestUiDraws::anchorDrawn`): at `warp 2/0` and `7/0` the map sits 16 columns in from the 16:9 edge as from the 4:3 one, in real and in-between presents, and 4:3 is byte-identical to the build before, two runs each (2026-12-09, `scratch/tombaa09/map_before_after.png`, `a07_map_before_after.png`). `warp 9/0`'s black left margin is not a cull: the room is one model (A09 FUN_8010A228's), every record of it is emitted with the column cull opened at 21:9 and no record fails the GTE test, and none projects left of column -39; the margin is outside the authored room (2026-12-09, `scratch/tombaa09/notes.txt`, `a9_169.png`). Open from the 2026-12-09 scan (one hidden 16:9 run per warp area, boss, door, game over, ending and subscreen; `scratch/tombascan/scan_summary.txt`, `scan_margins.txt`), most visible first: A04's band sky FUN_80118448 still spans [0, 320) in a story state no warp reaches (issue 0133); no owner reports draws culled at the 4:3 edge at run end, so margin gaps are found only from pictures (the cull's queue cap rejected nothing in any state, read from the `cullpush` debug channel).

### S006 — Tomba! 2 interpolation covers moving camera, objects and effects

Gap: Every screen that draws replays its guest draw section at blended inputs (`DrawReplay`, `DrawSection`; `plans/replay-interpolation.md`): the field and room draws with the pause menu, menu pages, A03's cart ride, a door's fade frames, SOP's narration and draw tail, the title menu and the attract demo. The update block's letterbox, dialog panel and `UiSprite` draws are rebuilt at t (`UpdateBlockDraws`), and palette cycles cross-fade (`PaletteCycles`). Not replayed: memory-card pages (their BIOS calls refuse an in-between, so they show whole), the stepped boot cards, frames that draw nothing (loads) and declared cuts. Paced `warp 0/0` running right: 698 of 701 simulated 60.00 Hz vblanks advance half a tick, 3 repeat (2026-11-11). Tomba's run bob (his animation's root offset) blends with his pose, and his part angles blend across keyframe and animation switches (issue 0068, 2026-11-14: running in-betweens within 2.1 sink px of halfway, RAM identical with in-betweens on and off over 1638 pad frames). Tomba's pan +0x14E (the idle sequence's turn to face the camera) blends the short way from 0 when the earlier tick did not pan (2026-11-14, standing in `warp 0/0`: before, each in-between of the turn sat on the newer present, 6.7 to 7.1 sink px off the midpoint of its neighbours, `scratch/s006p/pan_sheet_before.png`; after, 0.1 to 2.1 px except the turn's first tick at 6.8 px, `pan_sheet_after.png`; RAM and scratchpad identical with fps60 off and on at 870 pad frames over the turn and two stomps, `ram_identity.txt`). The camera shake's in-betweens draw the later tick's shake over the blended unshaken camera (`ShakenView`, issue 0071, 2026-11-14: over the idle stomp at `warp 0/0` every in-between within 0.8 sink px of the later present, `scratch/t2shake/shake_sheet_after.png`). The section replayed at t=1 matches the real draw byte for byte in 5375 of 5375 draws of a boot, `warp 0/0` and the idle stomp (temporary probe, not committed, `scratch/t2shake/a2`); the one miss before was the opening's fade-out step, whose trailing fade the replays linked a frame late (`DrawReplay::noteTrailingFade`, issue 0057). The 2026-12-09 scan (`scratch/tombascan/scan_summary.txt`, the same runs at 16:9) refused no replay and left no record track more than 2% unpaired in any state. Open: update-block 2D calls with no `UpdateBlockDraws` owner are drawn at the logic rate in every in-between (`unowned_2d_writers.txt`): 0x8005019C from 0x801087DC (the field's button prompts, areas 6 and 16-19 and the village door, 90 to 540 calls a run), 0x8005019C from 0x80108CF8 (A03's cart-ride Failed page, 320) and 0x8007E1B8 from 0x8007E928 (the game-over menu, 498); the run-end `update-draws` line counts them without naming the writer, which only the `update-draws` debug channel does.

### S007 — Tomba! 2 accepts native player input through representative gameplay

Gap: Held pad input walks and jumps Tomba in the seaside field for 402 frames with the reference agreeing; other areas, menus and combat undriven.

### S008 — Tomba! 1 selected executable and disc provenance established

Evidence: `SCUS_942.36`, 559,104 B, SHA-1 `81cbc79f0230aeb4252e058039f47ac95a777f5a`, entry `0x8006B58C`, text `[0x80010000,0x80098000)`, `SYSTEM.CNF` agreement before publication.

### S009 — Tomba! 1 identity, isolation and independent startup evidence exist

Evidence: a 35-field CRT0 boundary.

### S010 — Tomba! 1 reaches representative gameplay as a native/Lightrec product

Gap: Start at the title reaches the first field and the dev `warp` enters other areas through the game's own transition (`titles/tomba1/docs/project-state.md` S004). The real-window play check (2026-10-16) misses two vsyncs in a row at the New Game hand-off (psxport issue 0159) and none in 75 s after the warp. Representative gameplay beyond area 0 and 1 is unshown.

### S011 — Tomba! 1 true widescreen works in the actual product

Owned by `titles/tomba1/docs/project-state.md` S005, which holds its evidence and gaps; whether to widen the gameplay object cull is open (`titles/tomba1/docs/issues/0012-object-visibility-cull-is-gameplay-state.md`).

### S012 — Tomba! 1 and Tomba! 2 game-engine implementations are isolated

Evidence: Tomba! 1 owners live only under `titles/tomba1/` and import no root `game/` source; both link into `tomba2_port`, and `tomba_title_link_isolation` finds no external name both trees define from their own sources (psxport's `title_link_isolation` fixture pair must report one).

### S013 — Tomba! 1 exposes widescreen only, no unrelated enhancement modes

Evidence: `titles/tomba1/enhancement_scope.json` is `{"widescreen": true}`; the title surface rejects 60 fps, native rendering and lerp.

### S014 — Tomba! 2 sound effects and music work throughout the game

Gap: Native audio and CD/XA owners exist; the per-vblank sequencer tick runs again on the slots its own trampoline reads, but not yet observed through representative Lightrec gameplay. The 3 s of silence between the opening narration and the first field after New Game is the game's own (2026-11-14, `scratch/s014/`): the narration clip (XA file 1 channel 7, LBA 66515..75523, requested whole) is silent on the disc from its sector 628 on (`narration_tail_levels.txt`, played off the disc by `xadump`), and the host output falls silent at sector 629 (field 2995) while the guest keeps streaming it. The SOP scene object FUN_800527C8 then counts out its own waits and sets 0x800BF839 (field 3108), the field mode fades out over 31 ticks, stops the clip (field 3172), loads area 0 and starts its music, channel 4 LBA 84515..97979 looping (field 3178); output is non-zero from field 3182 (`u1/run.log`, unpaced, the same fields as the paced `scratch/rt1114/t2`). Host output follows each guest XA request within 4 fields; the port's loads take no time, so the hardware's gap is longer. Area music starts at the CD fade the game left and fades in only by the game's own ramp: the field's fade-in object FUN_8002655C cuts the fade to 1 and ramps it to 0x47FF (FUN_80075CEC), 0x100 a frame in the mixer FUN_80075824; the clip start FUN_8001D2A8 writes no fade (tomba2-decomp `docs/notes/cd-audio-fade.md`). The port's own zeroing at clip start (`MusicCoord::musicFadeIn`, which also poked the SPU CD volume) is gone (2026-11-14, idle boot `scratch/t2shake/ram1/run.log`: the area-0 music request at frame 766 with the fade at 32767/32767, then 257, 513, 769 ... toward 18431 from frame 767).

### S015 — Tomba! 2 saves, reloads and survives a full restart

Verified: a save sign's own manual save survives the end of the process and reloads through both the title's Load
Game page and Continue, with the state image unchanged. The save sign is the field object FUN_800739AC
(`beh_scene_ui_trigger`): Circle reads it (the area name), Circle again asks "Save?", Cross (Yes) sets the saved
position (`0x800BF890..98`, sector `0x800BFE38`) and opens the CRD save page (sm[0x6B] 8). The saved state is the image
RAM `0x800BF870..0x800BFE63` at card file offset 0x380 (tomba2-decomp `docs/notes/memory-card-saves.md`).

Shown on Fedora (2026-12-10, hidden, unpaced, `ires=0`, fps60, sink 3840x2160, own card and settings per run;
`scratch/tsave/`, scripts `save_route.sh`, `route.sh`, `card.py`). Save runs on a blank card: New Game, `items-all`,
`flag set 200 77`, `warp 2/0` (the Coal-Mining Town; its arrival autosave wrote file 14), `spot` beside the town's save
sign, then the sign's prompt and the save page (slot 1, file 01, Yes, "Save OK") wrote file 00: area 2 entry 1, the
items, flag 200 = 77, the sign's position; the process then ended (`save1_route.png`, `save2_route.png`). File 00's
image equals RAM on the save page byte for byte apart from the play-time word `0x800BF878`, and the two save runs'
files differ only there. Four fresh processes on copies of that card (and its autosave copies), two through Load Game
(slot 1, file 01, Yes; `load2_route.png`) and two through Continue: in each, RAM `0x800BF870..0x800BFE63` the frame
the load landed equals file 00's image (0 of 1524 bytes differ); in free roam only the play-time word has moved
(Continue: none yet); Tomba stands at the saved spot (10113, -2060, 3286) beside the sign in area 2
(`load1_field.png`, `cont2_field.png`). Two `door` warps each then autosaved to file 14 and rotated the copies
(newest plus three backups, all file 14's bytes); file 00's bytes (sha1 b842e2da) are unchanged on every card
(`evidence.txt`). The card files sit one frame into their blocks, as every psxport card does (psxport issue 0215).

### S016 — Tomba! 2 movies play correctly

Gap: FMV/CD owners exist with pre-migration coverage; unobserved on the Lightrec product. Guest time follows the
movies (psxport issue 0224, 2026-12-09, `scratch/movieclock/`): each movie step's fields (`Fmv::takeStepFields`)
are the next frame's, delivered to the guest clock and run as its per-field work (sequencer tick, SPU, VBlank
callbacks); LOGO 514 fields (guest field 610 to 1124) and OP 4046 fields (1138 to 5184), each the stream's length
to the field; the movie lines of two runs identical; `PSXPORT_AUTO_SKIP` still ends OP by Start (frame 32, 64
fields).

### S017 — Tomba! 2 area and scene transitions work throughout the game

Gap: The dev `warp`, `door` and `leave` verbs arrive through the game's own field transition (`DevWarp`, `FieldTransition::step`; `door` through its fade-out and fade-in, `leave` through transition types 0-9, 8 only from a boss arena), and a scene change is a declared cut (`FrameCut`). Title to gameplay runs from boot and through `PSXPORT_AUTO_SKIP`. The 2026-12-10 walk (hidden, unpaced, ires 1, one process per pass, the product's own state and logs per transition; `scratch/tscan/`): every one of MAIN's 153 area entries (`AreaEntries`, 0x800A54A8) through `door`, and entry 0 of all 22 areas through `warp` and `leave` 0, 5, 6, 7 and 9. Each arrived in a running field with no fault, no guest exception, a field counter advancing and no black after the door's fade (the corridor fades to white and back in 78-108 frames), except as listed. Fixed: area 7 entry 3 arrives in machine 4's hooked run (G:80107444, sub-state 3), which `DevWarp::phase` refused as not running, so every verb was refused there; it now counts as running (`door 7 3`, `door 0 0`: both arrive, two runs, `scratch/tscan/proof/m4r*.json`). `leave` type 8 from a field jumped through a null pointer in the clear step (G:80107F3C reads the arena's card picture); only the arenas' clear steps request 8, so the verb refuses it outside areas 10-15 (`leave 1 0 8` refused, then `door 10 0` and `leave 0 0 8` arrive in area 0, two runs, `proof/t8r*.log`). Fixed: arriving in A08's room 7 or 9 loaded the room file over the area's scenery lists, because the native area load moved class 15 by 0x1000 instead of 0x11000, so a same-area transition out (`door 8 16` then `door 8 17`, `door 8 19` then `door 8 20`) stopped the product; the load now matches retail and picks retail's scenery sets for entries 16-24 (issue 0135, two runs, `scratch/a08room/runs/`). Open: area 6 entries 6-8 (room 9) draw the variant pack's garbage model in the story state the warp leaves (issue 0070); `leave 21 0 5` reaches the ending area and the product faults at the ending's own exit (area 21 is reached by the `ending` verb, not a door); `leave 6 0 6` within 90 frames of `door 5 0` is consumed by A05's arrival scene object (type 6 belongs to `FUN_800527C8`), which sends Tomba to area 4 and holds machine 3. About nine intervals of each transition are held at the logic rate (owner journal `not-replayed`, GAME stage outside the field). Arrivals in a scene hold (letterbox cue 0x1F800137 still 1 or 2 after 90 frames) are listed, not judged. Door and exit links from the source side (each overlay's exit objects and their destinations) are not enumerated: the overlays write the destination through a base register, so only the arrival side is covered.

| area | entries | door (type 1) | warp | leave 0 | 5 | 6 | 7 | 9 |
|---|---|---|---|---|---|---|---|---|
| 0 | 12 | 12/12 | ok | ok | ok | ok | ok | ok |
| 1 | 33 | 33/33; dark rooms 15-21, 24, 26, 28; scene hold 2, 4, 31 | ok | ok | ok | ok | ok | ok |
| 2 | 9 | 9/9; dark room 8; scene hold 2, 8 | ok | ok | ok | ok | ok | ok |
| 3 | 1 | 1/1 | ok | ok | ok | ok | ok | ok |
| 4 | 9 | 9/9; scene hold 0, 7, 8 | ok | ok | ok | ok | ok | ok |
| 5 | 9 | 9/9; scene hold 3, 6 | ok | ok | ok | ok | ok | ok |
| 6 | 21 | 21/21; garbage model 6-8 (0070); world fades in late at 4, 5, 10; scene hold 16 | ok | ok | ok | to area 4 (A05 scene) | ok | ok |
| 7 | 4 | 4/4 (entry 3 fixed) | ok | ok | ok | ok | ok | ok |
| 8 | 25 | 25/25; 16 or 19 then 17 or 20 fixed (0135); dark rooms 14, 15, 19; scene hold 12 | ok | ok | ok | ok | ok | ok |
| 9 | 1 | 1/1 | ok | ok | ok | ok | ok | ok |
| 10-15 | 2, 2, 2, 2, 3, 2 | all; boss intro scene hold | ok | ok | ok | ok | ok | ok |
| 16-19 | 1 each | all | ok | ok | ok | ok | ok | ok |
| 20 | 6 | 6/6; scene hold 4, 5 | ok | ok | ok | ok | ok | ok |
| 21 | 6 | 6/6; ending scene hold | ok | ok | faults at the ending's exit | ok | ok | ok |

"Dark room": the record picture's mean stays under 3 of 255 after the fade, with Tomba and the room's lit parts drawn (`scratch/tscan/out/dark_sheet.png`, contrast-stretched).

### S018 — Both titles removed their offline guest-source product paths

Evidence: No emitted guest source, generator, static dispatch or generation-only selftest remains; both CMake graphs build native/Lightrec products.

### S019 — Linux x86-64 asset-free native/Lightrec CI builds and tests the repository

Evidence: Hosted `Linux x86-64 build` job builds `tomba2_port` through psxport's `tools/port/consumer_build.py`.

### S020 — Windows x86-64 native/Lightrec CI builds and tests the repository

Missing capability: No Windows product composition or hosted build; CMake graph and psxport presentation unproven there.

### S021 — macOS x86-64 and arm64 native/Lightrec CI builds and tests the repository

Missing capability: No hosted macOS build; executable-memory publication, icache coherence, ABI and SDL presentation unqualified on arm64.

### S022 — Android arm64-v8a native/Lightrec CI assembles and tests the repository

Missing capability: No application, Gradle/NDK composition, `android-port` consumption, touch layer or SAF setup here.

### S023 — Tomba! 2 loads complete without loading-only waits or presentation

Gap: CD reads complete at once (psxport's instant disc), so every load finishes inside the caller's field. The "Loading....." card's only caller was `FUN_80044BD4`'s wait loop; `Scheduler::spawnAndWait` overrides it and runs the task to its end in the caller's field (A00's room init FUN_8010AC20 on area 0 entry 7), so it presents nothing. Measured from the request to the first field-running frame (sm 2/1/2/1), 2026-11-12, `scratch/s023/`:
- area change without a door (`warp 1/0`): 4 frames, the field machine's own steps (request, load, area select, area init), then the area fades in from black under player control;
- door (`door 0 9`, `FieldTransition::main`): the door corridor is a scene, not a wait: 150 frames, five seconds (fade in 31, the torch-lit walk 88, out to white 31; issue 0159), over a load that is complete on its first frame. Start or Cross skips it through case 3's own last step (`FieldTransition::skipCorridor`): 14 frames with Start at frame 12, then the guest's arrival fade from white, Tomba placed at the same entry.
Measured 2026-11-14, `scratch/s023b/` (the RE is the decomp's `docs/notes/scene-transitions.md`):
- new game (New Game press to `fieldRun` running area 0 in load mode 4): SOP's narration ignored Start through its 31-frame fade-in and then took a 31-frame fade-out; the scripted opening's Start took case 10's 31-frame fade; the field ran at +113 at the earliest (+187 with Start at +40 and +150, `ngskip_before`). `Sop::skipNarration` takes Start in the fade-in, crawl and fade-out alike and goes to the fade-out's last step, and `fieldRun` case 9's Start seeds case 10 with its last step: Start at +5 ends the narration at +6, Start at +30 in the opening runs case 10 once, and the field runs at +37 (`ngskip_after_sheet.png`). The opening itself is a dialog cutscene the player advances;
- transition types 5, 6 and 7 (`leave 1 0 5|6|7` from area 0): three one-frame variant steps holding the last picture, the field running at +7, then the destination's arrival fade under control (`leave_sheet.png`). Nothing to remove;
- type 8, the boss-clear card (`warp 10/0`, `leave 6 7 8`): `FUN_8003EBE0` shows the arena's card for 420 frames with no pad test; the field ran at +431 (`leave8b_sheet.png`). Start ends it through its own last frame (`FieldTransition::skipClearCard` sets its count to 0x1A4): Start at +20 ends the card at +20, field at +25 (`leave8skip`). Case 0 now loads the card picture through `Asset::preloadTexgroup` with sm[0x6E] seeded (`cardPictureLoadBd4`); calling `FUN_80044F58` inline without the seed aborted on its cycle budget;
- memory-card pages (game over through `spot 1 0 24 8576 -2600 14400`, then Save? Yes or Load data): from the press, 3 frames hold the menu while CRD loads, 2 are black, then "Checking MEMORY CARD..." for 13 frames before the slot browser takes input (save: press +160, browser +179, `card5_sheet.png`; load: press +190, browser +209, `card6_sheet.png`). Of the 13, 11 were the check page's own count before it reads a port result (CRD `0x8018DC2C`); `CardCheck::step` waits only on the results: save from the press, the menu 4 frames, 2 black, "Checking MEMORY CARD..." 4, the slot browser at +10 instead of +19 (2026-11-17, `scratch/wsgap/cardafter/drive.log` browser state 1 at +167 with the press at +160; frames `scratch/wsgap/card_after_sheet.png`). The 4 left are CRD's per-port detect (`0x8018A1E8`), one `_card_info` and one event poll per port over psxport's instant card; issue 0069;
- `FUN_80127798`'s node[5] = 3 path is an in-area event (a jingle, Tomba's action 0x71 and a camera fly-to), not a load: it writes neither the pending byte nor the transition type. Out of scope.
### S024 — Tomba! 1 loads complete without loading-only waits or presentation

Gap: Every Tomba! 1 load runs through the loader task `0x80021340` (the RE is `titles/tomba1/docs/re-frontier.md` T1-07b). Each of its steps (queue check, Setloc, CdSync, CdRead, CdReadSync, unpack, queue advance) ended in a one-field sleep that waits on the drive, so every file cost about seven fields over psxport's instant disc. `DiscLoader` runs the loader right after the flip `0x80016940`, through its steps and its unpack's budget exits, until it exits or a step makes no progress. It runs after the flip because a flagged file unpacks into the packet pool `0x800B3188`: run inside the task pass, the unpack overwrote the packets the requesting task had just linked, the flip drew them, a `GP0(C0h)` among them left the GPU in a VRAM read (GPUSTAT `0x4A82220A`: bit 27 set, bit 26 clear), and the next `DrawSync(0)` spun at `0x80061394` (issue 0012, closed). Measured unpaced and hidden from the request to the first field-running frame (machine 1 state 1), 2026-11-14 (before `scratch/s024/` `ng0`, `w0`, `ng1`, `w2`; after `scratch/i0012/` `a1`, `n1`):
- area change (`warp 1/0` from area 0, machine 7 like a door `0x8002CFFC`): 192 frames at first, 41 with the per-field loader (34 of the blinking NOW LOADING card), 8 now: the presents show the field once, the clear for 6 (the machine's own steps), the card once (state 5's request pass), the clear once, then the field fading in (`scratch/i0012/a1_sheet.png`, `a1_sheet_late.png`; before `scratch/s024/w2_sheet.png`). Tomba lands at x 0x03A3, y 0xFF44, area 1 section 0, and moves to y 0xFF45 four frames later, in every run;
- section change in the same area (`warp 1/1`): 24 frames before, 8 now, no card; area 1 to area 0 (`warp 0/0`): 50 before, 8 now;
- New Game (gameplay task start to `BOY.STR`): 164 frames at first, 51 with the per-field loader (43 card), 8 now with one card present (`scratch/i0012/n1_sheet.png`); Start in the movie at +48 runs the field at +53, Tomba at area 0 entry 0 (x 0x0040, y 0xFEC8) as before. The movie and the title menu's fades are the game's own and Start already ends the movie.
- life lost (`lose-life` in area 1 section 0, a hit worth the whole vitality written as the game's damage sites write one, `DevLifeLoss`), counted from the hit, 2026-11-14 (`scratch/s024/` `l2` without a press, `l3` with Start): +1..+13 the knockback (vitality 4 → 0, hurt state `0x8009BCA0` 1), +14..+134 the death pose (hurt mode step 2 state 2), both the game's own; +135 field machine state 2 takes the life (lives `0x8009BCE8` 3 → 2) and enters machine 0 `0x8001B0A4` state 5; +136..+255 state 6 holds the pulsing TRY AGAIN card (`0x80023E44`) for its 120-frame countdown `+0x5E` with no pad test and no load behind it; +256 its terminal restarts the section's machine (`0x8001CF7C`, area and section unchanged and `0x8009BCDC` set, so no reload); +257 the field fades in with Tomba dropping in at x 0x03A3, y 0xFE40; +260 he is in the normal mode. Start in the hold (`ScreenSkip`) sets the countdown to its last frame, and state 6 runs its own terminal: pressed at +138 the field returns at +140 and Tomba is in the normal mode at +143, 117 frames sooner, and the 32 frames from the terminal on are identical to the unpressed run (machine, player mode, vitality 4, lives 2, area 1/0, every position; `l2_tail.txt`, `l3_tail.txt`; frames `scratch/s024/l2_sheet.png`, `l3_sheet.png`). Not measured: the first life lost after a load or the inventory, where `0x8009BCDC` is clear and the terminal reloads the area through `0x8001CE80(1)` and machine 0 state 7's loading card. No boss or event card was found between the area machines.

### S025 — Tomba! 2 files in-app bug reports (B key) with a replayable reproduction

Gap: Headless REPL `bugreport` at pad frame 2400 saved the presented shot, the PSX render of the same ordering table (`Engine::captureBugReportReference`), `repro.pad` and its start card under `PSXPORT_BUG_REPORT_DIR`; replaying the report and filing again at 2400 was byte-identical. Measured before the native renderer was deleted; not re-run since. The windowed B key and form are unrun by an agent. Saved by default under `<user data>/tomba2/bug-reports/`.

### S026 — Tomba runs through psxport's multi-title host and in-window picker

Gap: Both titles are catalogued. The selector is psxport's static picker: Tomba! 2's panel is its 320x240 title illustration decoded from `TOMBA2.IMG` set 2 (`game/core/assets/title_art.cpp`), Tomba! 1's its title screen composed from the `A0001*.GAM` pages (`titles/tomba1/game/assets/title_art.cpp`), both drawn at one 6x scale on a 3840x2160 sink. Verified headless on 2026-11-25 (`scratch/picker/t2`, `t2b`): selection moves change widths and colour only, `pick tomba2` boots it, `session return` comes back to the selector, and two runs give identical selector frames. Not run in a real window by an agent.

### Draw distance (issues 0082, 0084)

Why these three (measured 2026-12-24 by the ground cells listed, `PSXPORT_DEBUG=groundlist`, at 0 to 1000 % more, from four places in the town and
the first entry of fifteen other areas): Far is what the port has always started with, and in the town it lists up to three times the
ground (98 cells become 335 from one place), which shows wherever nothing nearer hides it, as from the cliff top (0089). The town has the longest view, and it ends at three times the original's distance (292 cells at
twice, 333 at three times and at every larger one); the other areas end at twice or earlier, but for a cell or two. Farthest is four times, a
step past that for the views not tried; where the area has ended it costs nothing.

`PSXPORT_TOMBA2_VIEW_DISTANCE` (menu row "Draw distance": 0 Vanilla, the original's; 1 Far, twice it, the default; 2 Farthest, four times it; `ModSettings::drawDistance`
over psxport's `psx::game::DrawDistance`): `Cull::farLimit` grows the far limits of the object cull FUN_8007712C and
the cone cull FUN_8002B278, so an object in view stays drawn and running that much farther out; the near limit and
the cone are the guest's. An object only the longer reach or the wider cone keeps joins its render queue when the draw
takes it (`Cull::appendWidened`), so the areas' object collision pass, which pairs the same queues, sees exactly what
retail queues (0093; tomba2-decomp `docs/notes/object-collision-pairs.md`). In A00 the lengthened gather triangle draws every ground cell past retail's reach, whatever view group the camera is in, so the town shows from the cliff top, and an object past retail's reach is drawn only over a drawn cell (`GroundFootprint`, 0089); the cells past the guest's 0xFE-slot list are kept host-side for the entity loop, so all are drawn (0126). Every area and the opening's SOP list and draw their cells the same way, with no limit on their number (`SceneryWalk`, plan 0175). Up to Far a cell past the ordering table's depth is left out before its cost; at Farthest it is drawn, farthest first, behind everything nearer (`FarGround`), but not on the mine cart ride (A03). The view group's bits decide only cells that the 4:3 frame's wedge touches, so the wide margins show the ground the 4:3 frame never framed (0098). An open model part that is a convex solid is drawn closed, so the bird's pole in the 16:9 margin stands solid (`OpenParts`, plan 0072, 0098). It brings back the windmill rotor (0082) and a chest past the waterfall (0084).
Sector gates: many A00 behaviours hide an object whenever Tomba stands outside a fixed range of collision sectors
(tomba2-decomp `docs/notes/sector-visibility-gates.md`). `AssemblyViewGate` (FUN_80130AC4) runs the gate's own part
culls there instead, which shows the bucket-and-beam assemblies on the cliffs past the rope bridge (0084). At the 0084 report's
state game logic is 28.6 Minsn per logic frame and present 62.4 (19.1 and 49.8 with neither change; `PSXPORT_DEBUG=perf`,
2026-12-01). The other sector gates are not yet changed.

### Cutscene speed-up (plan 0066)

Holding Dash (Square, let go since the scene began) while a cutscene has the letterbox open runs four passes of the main loop per frame,
and its dialog pages complete and turn as taps would (`CutsceneFastForward`); only one pass a frame ticks the music
and the SPU, so sound keeps real time (2026-12-03, `scratch/i0066/`). At the 0066
report's state the village cutscene ends in about 80 frames held, about 240 with taps, with no torn frames at
60 fps or 30 fps (`scratch/repro/p0066/h60_sheet.png`, 2026-12-01). A yes/no prompt inside a cutscene is not yet
checked.

### Native depth (issue 0083)

psxport's per-pixel depth (`docs/presentation.md` Depth, setting `PSXPORT_DEPTH`, default on) tests two Tomba 2 draw
sites as `Polygon` with an 8-view-unit bin: the A00 ground and scene entity loop FUN_801401B8
(`OverlayGroundGt3Gt4::markDepth`) and the billboards (`Render::markBillboardDepth`: FUN_8003C8F4 and its composes
FUN_8003C2D4/C464/C788/C5F8). `Render::billboardEmit` places each corner with its projection's depth, less four view
units per step of the node's bucket bias (node + 8) and half its view width nearer (its front, issue 0085), so an opaque billboard behind nearer rock is hidden where
retail's average-depth sort drew it over (0083). `AreaDepth` (`game/render/area_depth.cpp`) marks A01's ten ground,
scenery and object drawers the same way (0195). Other opaque world emitters still draw in slot order.

### S027 — Tomba! 2 pit void-out mod: a pit falls "into the pit like normal then void out instead of game over" (setting, default off)

User, 2026-12-06: the pits-void-out mod plays the drowning animation; it should
play the normal pit fall, then void out instead of a game over (issue 0122).

`PSXPORT_TOMBA2_PIT_VOID_OUT` (the menu's Gameplay row "Pits void out", `tomba::ModSettings`): `HazardFall`
(`game/player/hazard_fall.cpp`) owns the death-floor fall `0x800678E8` (substate 5). Its step 0 zeroes vitality
(`0x8006793C`, `0x80067944`); the fall, the respawn pick `0x800662D8` and the reload request `0x800BF80D = 3`
follow, and the field run makes that reload the game over only because vitality is 0. On, step 0 runs natively with
water's damage (`Tomba_waterFallDamage`'s outcome: one point, sound 0x23, or 0x24 when it was the last) in place of
those stores; the rest of substate 5 is the original. Off, the original runs untouched. The RE is in the decomp's
`docs/notes/hazard-falls.md`.

Shown on the Ally (2026-12-06, `spot 1 0 24 8500 -2600 14400`, area 1's death floor, `scratch/pit/pitdrive.py`):
off, substate 5, vitality 4 → 0 and the Game Over screen; on, substate 5 throughout, the same fall through the red
void past the chain (`scratch/pit/ev/fall-compare.png`, presents 44..72 of the three runs; their per-present
differences match the run-to-run difference between off and the 1-vitality run), vitality 4 → 3, then the fade in
at area 1 entry 1 standing with 3 vitality (`ev/on-respawn.png`); on with the maximum vitality held at 1
(`PSXPORT_GUEST_POKE=800BF87D:1:1`), 1 → 0, the same fall and the Game Over screen (`ev/one-gameover.png`).
Areas 4, 11, 12 and 15 have death floors on the same substate (entered from their own Tomba ticks) and were not run
again for this change.

### S028 — Tomba! 2 autosave and title Continue

Verified: Continue is built: with a Tomba! 2 save on the card the title list leads with it, selected, and it loads the save written last (the card stamps each write; an older unstamped save falls back to play time) through CRD's own open/verify ops into GAME (`ContinueSave`); with none the list starts at New Game. The area-transition autosave is built (`AreaAutosave`): every pass of the field transition machine (sm[0x4a] 5, `FieldTransition::step`, all transition types 0-9) arms it, and the next area machine init writes it once Tomba has spawned: `Engine::fieldRun` case 0 (machine 2), or after the GAME image's own machines G:80107230, G:8010766C and G:80107790 (4-6; the area table G:80108F60 gives areas 2, 7 and 20 machine 4 and area 3 machine 5) return from their sm[0x4e] 0 init. Types 0 and 9 return to the field at once and load from sub-mode 1, and arrive the same way. The write is the game-over SAVE's: Arrival, not the load, because the load runs between the field's leave and the spawn, while `0x800BF880` (spawn with the vitality carried in `0x1F800194`) is still set: a save from there loaded after a restart with vitality 0, straight to the game-over menu. The file is the autosave's own: its last number while the card still holds that save, else the highest free one, so a manual save is never written; the card full of Tomba! 2 saves skips it with a warning. psxport's `CardAutosave` keeps each written file as the newest copy plus three backups beside the card (`<card>.autosave[.1-3].sav`), shows the autosave icon (`assets/rml/autosave.rml`, 120 presents) and restores a backup to the card from the menu's Game pane (refused while the file holds a save made over it); Continue then loads it as the newest write.

Shown on the Ally (2026-12-06, scratch card holding one manual save, file 00): Continue, three `door` warps (1/0, 0/1, 1/0) wrote file 14 three times and rotated the copies (newest 1/0, backups 0/1 and 1/0); a fresh process's Continue loaded file 14 into area 1 and played on (no game-over), a fourth door filled backup 3, and a third process's Continue loaded area 0 entry 1; file 00's bytes were unchanged throughout (`scratch/land/autosave_proof.py`, strip `scratch/land/as2/strip.png`). The icon shows in the bottom right corner of the presents after the arrival (`as2/icon-grid.png`), and the menu's Restore Last Autosave Backup put the previous autosave's exact bytes back on the card (`scratch/land/restore_drive.py`, `as2/menu-small.png`).

The game-over menu's "Save?" prompt (GAME `0x80106478` state 3, `FUN_8007ED5C`) is answered SAVE without being shown: `AreaAutosave::write`, then state 4 as the save page's done answer (state 8, result 9) goes, so GAME OVER is followed by CONTINUE/LOAD/QUIT; the save page state 8 and Circle's way back from CONTINUE to the prompt went with it. The pause page's save (sm[0x6B] 8, a save point's manual save) is the only other `FUN_8007BF20` save caller and stays.

Shown on the Ally (2026-12-06, fresh scratch card, file 00 manual): after Continue, `leave 1 0 0` (type 0), `leave 0 1 9` (type 9), `door 2 0` (machine 4), `door 3 0` (machine 5), `door 0 1` and the `gameover` debug option (the field run's own case 2) each wrote file 14 once; the game-over presents, shot every half and every tenth of a second, go from GAME OVER straight to CONTINUE/LOAD/QUIT with the autosave icon on the first of them, never "Save?" (`as3/gameover-sheet.png`, `as3/gameover-dense.png`, `as3/gameover-icon.png`); file 00's bytes were unchanged; a restart's Continue loaded file 14 and played on (`scratch/land/s028_finish.sh`). Machine 6 is hooked the same way; no area table entry names it.

### S029 — Tomba! 2 better water (setting, default off)

Partial: plan 0075 steps 1, 2, 3 and 5. `better_water` (Settings row "Better water", `ModSettings::betterWater`, off in faithful mode)
draws A00's sea and town-pool surface records (`WaterSurface`) shaded per pixel on their planes (each the guest's one
packet), swelling by three waves of world x, z and the frame tick (`ReplayClock`) and lit by the swell's slope, under a
second caustic layer: the same tile on a drifting world lattice at about half scale. A00's waterfalls
flow down their records in two layers at two speeds and their foam swells. A08's water (its field-object pair, the
guest's UV flipbook read from the packet), A0L's pool and A06's lake take the same shade, and A0D's opaque lake its
swell's light alone (2026-12-09, `UnlitModelEmitter`). Not owned (plan 0075 step 3): A0E draws no lake surface (its
water is `BackdropPlane`'s waterfall mirrored), and A04's stream, a vertical strip, is drawn at none of A04's entries.
With sea and sky on, OpenSea's near water takes the same shade (step 6). Splashes and Tomba's entry and swim ring out where they met the water (step 4).

Shown on the Ally (2026-12-06, `ires=0`, fps60, sink 3840x2160, unpaced, from the sea and town states, presents
150-155): off, every present byte-identical to main 63d0ff94, main and the change each run twice; on, the two runs
identical to each other, and the near sea moves on every present, in-betweens included (mean change per present in
the crop 2.92, 1.27, 0.66, 0.55, 0.49 grey levels; off 2.57, 0.71, 0, 0, 0 while the palette tick holds). Guest RAM
after 200 frames on differs from off only inside the packet pool (0x800C125C-0x800C374A). Crops:
`scratch/land/water/ev/sea_water_sheet.png` (top off, bottom on).

With the caustic layer (Ally, 2026-12-06, same settings and states): off byte-identical to main d9401a6b in every
present, each run twice; on, two runs identical; the near-sea crop changes on every present (3.16, 1.59, 1.00, 0.92,
0.94 grey levels; off 2.50, 0.66, 0, 0, 0). Still, off left and on right: `scratch/land/water/ev2/sea_still_off_on.png`;
six consecutive presents on: `scratch/land/water/ev2/sea_motion_on.png`.

Falls and foam (Ally, 2026-12-06, same settings, from A00 entries 2 and 11 and the sea and town states): off
byte-identical to main 47282434 in every present, each run twice; on, two runs identical. The fall's crop changes
on every present on (7.92, 7.34, 6.77, 5.26, 5.88 grey levels; off 5.84, 2.86, 4.83, 3.37, 5.83, the guest's own
scroll of 2-4 px a present at 4K); the slow layer alone moved 26-30 px a present. The fast layer first read the tile
mirrored across the fall, which put the tile's transparent ragged edge into the fall's bright side as dark holes
(shown by drawing each layer alone); both layers now read it at the same place across. Spot crop:
`scratch/land/water/ev3/fall_spot_off_on.png`. Still, off left and on right:
`scratch/land/water/ev3/fall_still_off_on.png`; six consecutive presents, top off and bottom on:
`scratch/land/water/ev3/fall_motion_off_on.png`.

A06's lake and A0D's lake (Fedora, 2026-12-09, same settings, presents 1-8 from `warp 13/0` and from `warp 6/2`
with `spot 6 2 3 19744 -2600 11168`): off byte-identical to main 5dad5fd4 in every present at A0D, A06 and A08 entry
1, each run twice; on, two runs identical (A08 identical to main's on); the shade's own change moves on every present,
in-betweens included (A0D lake crop 1.73-2.99 grey levels a present). Still, off left and on right:
`scratch/water3/a0d_still_off_on.png`, `a06_still_off_on.png`; six consecutive presents, top off and bottom on:
`scratch/water3/a0d_motion_off_on.png`, `a06_motion_off_on.png`.

### S030 — Tomba! 2 better fire (setting, default off)

Partial: plan 0077 step 8 (2026-12-16) replaced steps 1-3, 6 and 7. `better_fire` (Settings row "Better fire",
`ModSettings::betterFire`, off in faithful mode) draws A01's flames (effect kinds 0x201-0x203), A06's blue fire and
the sprite-flipbook fire (the Flame Pig's flame, flame bursts, fire wall and burning boulder; Tomba burning) as
psxport's procedural `FlameShade` in place of the guest's packet: noise-eroded flame or burst ball, ramp from the
cell's CLUT, sparks, additive, time from the ticks the game played (`PlayClock`) so every present differs and the
pause menu holds it still; A01's crawling slime, lava pillar and flying pigs' carried flame and breath as plumes as wide as their cells; depth-tested at the fire's front
and never written, moved after later overlapping depth writers up to the first opaque
primitive wholly nearer than the fire stands. Not covered (plan 0077 census): MAIN's shared burst
sheet and A00's small flames; Tomba burning and the fire wall were not reached.

Shown (Fedora, 2026-12-16, `ires=0`, fps60, sink 3840x2160, unpaced): off, two runs byte-identical to each other; on,
A01's blob and `warp 1/14`'s eight flames, A06's blue fire and the Flame Pig's burst change on every present with no
cell blocks. Cost and crops: plan 0077.

### S031 — Tomba! 2's own pause menu and Options pages carry the port's rows

Partial: plan 0078. `GameMenus` (`game/ui/game_menus.cpp`) owns the pause menu's step and draw and the Options top page's
draw; Options, there and on the title, opens the port's own menu (`assets/menu/`) over the screen. The pause menu gains "Drop out Charles" while controller 2 plays Charles
(`Charles::dropOut`, the same path as controller 2's Start), its frame grown by one row. The retail
settings are rows in that menu (`GameOptions`). The Extras pages shown below were replaced on 2026-12-22.

Shown on the Ally (2026-12-08, hidden, unpaced, `ires=0`, fps60, sink 3840x2160, from the land lane's layer-14
`town.state`): the five-row Select Options page, Down to Extras, the Extras page, Left turning Better water and Better
fire on (the run's settings file then holds both, `[game-menus]` log lines), Circle back onto Extras, Triangle back
to play (`scratch/gamemenu/opt3/*_s.jpg`); with co-op on, controller 2's Start brings Charles in, the pause menu shows
four rows in a frame one row taller, Cross on "Drop out Charles" returns to play without him, the pause menu is back
to three rows, and controller 2's Start brings him back (`scratch/gamemenu/drop1/*_s.jpg`). The three-row pause page is
byte-identical to main 3ea84958 with Options and with Load data selected, each build run twice (`scratch/gamemenu/id/`).

Step 5 (2026-12-08, Fedora, same settings, from the boss lane's A0A arena state): Boss fights and Boss hit points open
a second Extras page (five rows fit above the footer); Left turns Boss fights on, Right steps the hit points 6 to 8
and holds there, Left steps back to 5, all saved to the run's settings file; the first page is byte-identical to main
092dc5df, each build run twice (`psx-tomba/scratch/boss/menu/`).

### S032 — Tomba! 2 boss fights you fight (setting, default off)

Verified: plan 0076, all six Evil Pigs (A0A-A0F). `boss_fights` (the menu's Gameplay row "Boss fights",
`ModSettings::bossFights`, off in faithful mode) gives the pig one bar of `boss_hit_points` (its row "Boss hit
points", default 6), shown as a second vitality gauge at the screen's right in the game's own art (`BossGauge`).
The bar is split into one phase per throw the pig needs (its own `+0x6E`: 3, the Last Evil Pig 5). Each blackjack,
weapon or jump hit (`BossFight::beforeTick`) takes a point; at each phase's mark (for 3 throws 2/3, 1/3 and 0 of the
bar) the pig is stunned: it no longer attacks, idles near Tomba and only then can be grabbed, and its throw lands in
the bag without aiming. Nothing refills; a hit past several marks leaves the pig stunned for each throw.

Shown on Fedora (2026-12-08, hidden, unpaced, `ires=0`, fps60, sink 3840x2160): with 6 points, two hits to the
first stun at 4, the throw into the bag, two more to the stun at 2; with 1 point, one hit and then two throws each
with its own stun; the last phase's stun at 0 and the capture card after its throw; in A0B-A0F, stun, grab,
the throw into the bag, the capture, "Clear!" and the robe (A0F: its closing scene); off, byte-identical to main over two runs each. Details:
plan 0076.

### S033 — Tomba! 2 better Tomba model (Visual Packs setting, default off)

Partial: psxport plan 0204 steps 3-6. With the Mods tab's Visual Packs row on, a pack in the player's user data
(`~/.config/tomba2/mods/<pack>/`) replaces Tomba's parts and page: `PlayerModel` (`game/render/player_model.h`)
projects each replaced part's mesh once and walks its triangles through the area's own list emitter's record steps
(overlay, unlit, lit) as `HostRecord`s, so the replay moves the parts, the OT orders them and his CLUTs still colour
him. `tools/better_tomba_pack.py` exports him from the running port (exports at several moments gather every block)
and builds the "better Tomba" pack: the game's own model with small details from `tools/better_tomba_detail.py` in
Blender (hair spike tips drawn out sharper, shins rounded with knee balls; the rest stays the game's, as rounding it
opened cracks) and his page at 4x indexed through Real-ESRGAN; nothing game-derived is committed. Shown 2026-12-08 on the Ally (off byte-identical to main over two runs each) and, for the
second and third passes, on Fedora: crops `scratch/model/q_*.png` and `p3_*.png` to `p6_*.png` (main checkout), cost and evidence in
plan 0204. His open hands and mouth-open head are block swaps the export gathers like the rest. Not covered: an area
whose list emitter is still guest code draws him retail; suits draw retail.

### S034 — Tomba! 2 downward and diagonal-down attacks (setting, default off)

Verified: plan 0079 steps 1-4. `down_attacks` (the menu's Gameplay row "Down attacks", `ModSettings::downAttacks`, off in
faithful mode): in the air, down with the attack sends the blackjack, the boomerang family and kind 11 straight down,
and down with a side diagonally down, through the game's own flight, hit pass and return (`WeaponSwing`:
FUN_80069BEC, FUN_8006B124, FUN_8006923C); on the ground they go level, as a down swing there would be lost in the
floor. Kinds 7-9 take no aim. Shown: a down swing knocking a field walker (area 0) with each aimed weapon, a
down-forward one with the blackjack, the ground swing hitting level, and off equal to the original by the override
differential and over two runs. A down attack from a jump strikes the Laughing Crying Forest's stake from above
through A06's weapon pass, which refuses every aimed weapon there by the game's own mask (the stakes take only the
hammer, whose strike already comes down), as it refuses a level swing; plan 0079 State.

### S035 — Controls of the games' own on keyboard and mouse, controller and touch (both games)

Partial: plan 0178, psxport plan 0282. Named actions with their keys, controller buttons and touch buttons (`docs/controls.md`,
`titles/tomba1/docs/controls.md`), every one of them changeable in the menu. Seen on the Ally 2026-12-24; what was not seen is in the plan.

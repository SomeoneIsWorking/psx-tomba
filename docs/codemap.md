# Codemap — Tomba! 2 and Tomba! 1

Where the code lives and what each owner owns. Feature chains are in `docs/features.md`, guest
function owners in `docs/guest-addresses.md`, model emitters in `docs/draw-emitters.md`, Tomba! 1 in
`titles/tomba1/docs/codemap.md`; the framework side is `external/psxport/docs/codemap.md`.

Frame loop: owned. `tomba::FrameDriver` runs one pass of `0x80050B08` (update `0x800788AC`, scheduler `0x80051E60`); `FrameCadence` replaces its VBlank gate. Tomba! 1: `titles/tomba1/docs/codemap.md`.

## Owners

| owner | path | owns |
|---|---|---|
| `tomba::Catalog`, `createCatalog` | `game/core/entry/catalog.h` | The product catalog: index 0 Tomba! 1, index 1 Tomba! 2, one picker panel each; the only place both title trees are named |
| `bootStubIdentity`, `mainExecutableIdentity` | `game/core/entry/identity.h` | SCUS_944.54 and MAIN.EXE size, SHA-256, PS-X EXE header and disc paths, from `config/images.json` |
| `loadMainExecutable` | `game/core/entry/main_handoff.h` | The stub-to-MAIN.EXE handoff: read from the disc, authenticate, load, set the entry registers |
| `tomba::Runtime` | `game/core/entry/runtime.h` | The `GameRuntime`: CRT0 and `bootInit`, stock library bindings and overrides, session, frame driver, scheduler, pad delivery, packet pool, frame cuts, widescreen (`AspectPolicy`: 4:3 over the boot cards), commands, audio, dev warp, world readout |
| `tomba::Session` | `game/core/entry/session.h` | Per-Game title state: `Engine`, render, CD and its save-state port, scheduler, audio, dev warp, override catalog, state producers, update-block call sites; the `eng()`/`rend()`/`fade()` accessors |
| `tomba::Settings` | `game/core/entry/settings.h` | `PSXPORT_NO_FMV`, `PSXPORT_AUTO_SKIP`, read once from the CVar registry |
| `tomba::ModSettings` | `game/core/entry/mod_settings.h` | The draw distance (`drawDistance`, the cull's far limits, default +100 %) and the optional gameplay mods' saved settings, each mod off by default and all off in a comparison run, and their settings rows, one per suit (`titleIntSettings`, `suitEffects`), shown by the menu's Mods tab and the Items tab; the first five (`extras`) by the game's Options → Extras page, four of them only there (`gameMenu`) |
| `Engine`, `StepReturn` | `game/core/engine/` | The stage driver: field run, frame ticks, task machine, object leaves, state dispatch, scene frame |
| `tomba::FrameDriver` | `game/core/frame/frame_driver.h` | One pass of the retail main loop FUN_80050B08 per frame (`CutsceneFastForward::passes` while a cutscene is held) and exactly one presentation fence (`docs/re/frame-loop.md`) |
| `BootCards` | `game/core/frame/boot_cards.h` | The SCEA card and LOGO movie before the first game frame, one step per `stepFrame`; held by `Session` so `TitleState` carries its progress |
| `decodeSceaSplash` | `game/core/frame/scea_splash.h`, `scea_asset.h` | The SCEA card's texture page and CLUT, decoded to the host picture `BootCards` shows |
| `FrameCadence` | `game/core/frame/frame_cadence.h` | The frame-rate decision, published into the guest's quota byte |
| `DrawReplay` | `game/core/frame/draw_replay.h` | Gameplay in-betweens, paused and attract frames included: the field or room draw replayed with its moving inputs blended (`ReplayFrame`), entered from `Render::frame`/`frameX` and, on a menu page, `Render::pageStep` |
| `DrawSection` | `game/core/frame/draw_section.h` | M:8003F9A8 or M:8003FA44, then in GAME the page step G:8010810C (the pause menu); or the page step alone on a menu page (`Render::pageStep`); or A03's cart-ride draw 0x8010B328 and the page step (`Render::ride`); or a door's fade frames, M:8003FA1C alone (`Render::frameLists`); or SOP's narration crawl alone; or SOP's draw tail (`Sop::kSceneryDraw`, `kListDraw`, `kGridDraw`, the text scroller); or the DEMO title (`Demo::kTitleEdges`, `kTitleItems`), as a replay section; `linked` names the OT chain of either display buffer |
| `UpdateBlockDraws` | `game/core/frame/update_block_draws.h` | 2D packets the update block links before the section (the letterbox, `Panel`, `UiSprite` calls), rewritten in each replay from their noted values blended through the replay's `GuestRedraw` |
| `DrawMotion` | `game/core/frame/draw_motion.h` | The tracks: view MATRIX and angles, Tomba (with his animation's root offset), the node pools and his weapon nodes, the render records' world MATRIX and part angles (live by `RenderRecordPool`'s free stack), the effect table, the tile-grid scroll, the area overlays' sway and UV scroll words; `ShakenView`, the camera shake's views rebuilt through the look-at |
| `render::WavePhases` | `game/render/wave_phases.h` | The phase A0D's screen wave read per model list in the last real draw; a replay places the wave's whole rows t of the way from it (`UnlitModelEmitter`'s `wave`) |
| `render::PaletteCycles` | `game/render/palette_cycles.h` | The CLUT rows the resident palette cycle owners upload (the scripted routine in A00/A0D/SOP, A00's object FUN_80131840), declared to the replay so an in-between cross-fades a row between its two ticks' frames |
| `ResidentImage`, `imageHolds` | `game/core/frame/image_residency.h` | Whether a named image (GAME, an area overlay) holds an address; a track's liveness while its overlay is resident |
| `FrameCut` | `game/core/frame/frame_cut.h` | Whether a sealed record is a cut (stage, area, sub-scene, SOP shot, camera re-place) |
| `FrameDiagnostics` | `game/core/frame/frame_diagnostics.h` | Per-frame title probes reported after the frame |
| `tomba::sched::Scheduler` | `game/core/sched/` | The guest task machine FUN_80051E60: three-slot table, yield/spawn/close, stage stanzas, synchronous task wait |
| `NativeOverrideCatalog`, `registerOverrides` | `game/core/overrides/` | Every native-override declaration, keyed by image identity and address; the guest call conventions (`guest_jal.h`, `guest_resume.h`) |
| `installResidentNatives`, `Engine::frameUpdate`, `Engine::drawOTag` | `game/resident_natives.h` | Natives outside any subsystem's registration; the per-VBlank update and the OT draw |
| guest structure types | `game/engine_types.h` | Native mirrors of the engine's in-RAM structures |
| `tomba::DebugMenu` | `game/core/debug/debug_menu.h` | The title debug menu (psxport `TitleDebugMenu`): the warp catalogue (area, entry; sourced area names, room entries marked) and position readout, items, event flags, sound test, `tp`, and the diagnostics verbs |
| `DevControl`, `DevWarp`, `DevItems`, `DevFlags`, `DevCameraPlace`, `DevDebris`, `DevApPopup`, `DevSubscreen`, `DevGate` | `game/core/debug/dev_*` | `warp` (and `door`, through the door transition's fades; `leave`, through scene-transition type 1-8; `spot`, an entry with Tomba spawned at a grid sector and position through the spawn's saved-position branch), `items`, `flag`, `camplace` (an area event's camera re-place, a declared cut), `debris` (the spawner M:80027144 thrown from Tomba), `ap` (the score popup M:80071B44 over Tomba), `subscreen` (the field subscreen opened as the page step's field arm opens it, the Items tab entered on an item) requests: armed by the debug menu, applied by the frame driver at a frame boundary |
| `tomba::diagnostics` | `game/core/debug/diagnostics.h` | Diagnostic verbs' bodies: `ents`, `node`, `geomblk`, `stage`, `seq`, `bgm`, `invtest`, ... |
| `AutoDrive` | `game/core/debug/auto_drive.h` | `PSXPORT_AUTO_SKIP`: the front end driven into GAME free-roam at frame boundaries |
| `VerificationCounters` | `game/core/debug/verification_counters.h` | Title verification tallies on the diagnostics channel |
| `LibapiIntr` | `game/core/hle/` | libapi interrupt-mask primitives and the VBlank count mirror |
| `Asset`, `Str` | `game/core/assets/` | LZ decompress, texture groups, VRAM upload through the GPU device, stage preloads; resident string leaves |
| `Engine::padEdgeFence`, `PadEdges` | `game/input/pad_edge_fence.cpp`, `game/input/pad_edges.h` | FUN_800788AC, the per-frame pad edge fence; the pressed-edge word its readers test (`PadEdges::startPressed`) |
| `Behaviors`, `tomba::ai::*` | `game/ai/` | Per-object and per-area behaviours, one `beh_*` file per handler; `zoned_attacker_abi.h` |
| `Actor`, `BehaviorDispatch`, `ObjectList`, `Animation` | `game/object/` | The guest object lens, behaviour dispatch, entity-list walks, animation VM, rewards, cube text |
| `ActorTomba`, `ActorInteraction`, `Collision`, `ActorTargeting` | `game/player/` | Tomba's actor (G block), item interaction, collision grid, targeting |
| `SuitAbilities`, `TombaStep` | `game/player/suit_abilities.h`, `game/player/tomba_step.h` | The suit word's ability bits and the owned-suit effect settings (`ModSettings::suitEffect`): a gate asks its `SuitAbility`, the light-clothes handicaps `lightlyDressed`; the shared frame of a native Tomba step (his fields, guest calls, the logged suit gate, channel `suits`) |
| `Airborne` | `game/player/airborne.h` | The airborne step FUN_800574E0, the ledge drop FUN_80056C00, the launch FUN_80055F48 and air actions FUN_80057C08, with their suit gates (Squirrel glide, Pig jump and stomp) |
| `RunSpeed` | `game/player/run_speed.h` | Tomba's x speed step FUN_80055FBC: the winged air steer (0x60) and the no-suit snow slide (0x30) gates |
| `ColdField` | `game/player/cold_field.h` | Area 5's cold field: the A05 Tomba tick FUN_8010A854 and the ice crust actor FUN_8012E454, their cold-immunity gate (0x640) |
| `ActionModes` | `game/player/action_modes.h` | Tomba's action modes 3, 6 and 0x10 (FUN_8005B63C, FUN_8005D16C, FUN_8005C26C) and their glide gates |
| `SlopeSlide` | `game/player/slope_slide.h` | the mode dispatch FUN_80058918: area 5's slide (mode 0x33, FUN_8010F948) where no area overlay owns it |
| `WaterEntry` | `game/player/water_entry.h`, `water_area_ticks.cpp` | The water landing FUN_800665F4, A00's floor tick FUN_8010E408 and the overlay areas' floor ticks (A06 FUN_8010B334, A08 FUN_8010B328, A0E FUN_8010967C) and A08's waterfall contact FUN_8010D334: swim with bit 0x100, else the hazard fall |
| `FreezeTouch` | `game/player/freeze_touch.h` | A04's Tomba contact loop FUN_8010F1CC; the ice monster's freeze in light clothes, lifted by an owned heavier suit (`FREEZE_GUARD`) |
| `SnowFieldTick` | `game/player/snow_field_tick.h` | A04's Tomba tick FUN_8010B024: entry 7's exit floor, the death floor, the winged-suit angle-wrap countdown |
| `Charles` | `game/player/charles.h` | Charles on controller 2 (plan 0064): his node spawned with FUN_8011C52C's init, his model and record template in the title data window, pad-2 drop-in and steering, the screen-edge hold, the fall return beside Tomba, and yielding to a scene's own Charles |
| `UpdraftContact` | `game/player/updraft_contact.h` | A01's steam vents FUN_8010D90C and A0B's updraft FUN_8010A93C: the lift, the Squirrel's longer reach (`SQUIRREL_UPDRAFT`), A0B's freeze and the robe's immunity (`FLAME_ROBE_FREEZE`) |
| `PipeAreaTick` | `game/player/pipe_area_tick.h` | A01's Tomba tick FUN_8010C7BC: the exits, the death floor, the fluttering Bird's sink in one column |
| `ClimbStep` | `game/player/climb_step.h` | Tomba's climb step FUN_80062A30: his place along a climbable, the drop off a moving rope's end and the winged suits' lower start (0x60) |
| `AssemblyViewGate` | `game/ai/assembly_view_gate.h` | The assembly FUN_8012EB54's visibility gate FUN_80130AC4; its sector misses run its part culls (tomba2-decomp `docs/notes/sector-visibility-gates.md`) |
| `HazardFall` | `game/player/hazard_fall.h` | Tomba's death-floor substate FUN_800678E8; under `ModSettings::pitVoidOut` it hands the fall to the water fall FUN_8006762C (`external/tomba2-decomp/docs/notes/hazard-falls.md`) |
| `Spawn`, `Pool`, `AreaSlots`, `ObjectTable`, `Placement`, `CollisionResolve`, `GraphicsBind`, `AreaEntries` | `game/world/` | Field object population, placement, collision resolve, render binding and the per-area entry records with their map-screen names |
| `SeaSector` | `game/world/sea_sector.h` | Plan 0068: A00's sector table copied with two open-sea runs joined to the beach, under `ModSettings::seaSwim`; each cell is the drawn ground above the sea (floor of the beach's kind) or water, with walls where the ground rises out of the sea and the beach fence mirrored for the ledge side |
| `GroundMap` | `game/world/ground_map.h` | The area's ground map (`g_GroundMap` 0x800ECF78): each record of every slot it lists, once |
| `GroundSurface` | `game/world/ground_surface.h` | The highest upward-facing drawn ground at a world x, z, from `GroundMap` |
| `RenderRecordPool` | `game/world/render_record_pool.h` | The render-record free stack FUN_8007AAE8; the record run's `MotionLiveness` |
| `Demo`, `Sop`, `StartBinStage` | `game/scene/demo.h`, `game/scene/sop.h`, `game/scene/start_bin_stage.h` | The DEMO front end (OP.STR), the SOP intro field and its narration (Start skips it, `Sop::skipNarration`), task-0's disc tables and boot preloads |
| `TitleMenu` | `game/scene/title_menu.h` | The title menu as one vertical list, Continue (with a save) / New Game / Load Game / Options (DEMO `FUN_80106824`; retail's Start Game list is gone, `Demo` s2 runs each item): left-aligned labels, the sword at the selected row, Up/Down move it; names each label's quad as a word glyph of `text_fonts::kLabels`, lettered from Sniglet at the target's resolution |
| `StrMovie`, `Ending` | `game/scene/str_movie.h`, `game/scene/ending.h` | A retail STR movie sub-sequence (host player, then the retail teardown); GAME sub-mode 3, END.STR then LOGO.STR then the Quit exit |
| `NarrationScroller` | `game/scene/narration_scroller.h` | SOP's narration crawl S:8010C79C: steps then places its lines; a replay places them at the blended scroll |
| `ScriptInterp`, `ScriptObject` | `game/scene/script_*` | The cutscene script interpreter and its vocabulary |
| `FieldTransition`, `SceneTransition`, `AreaFadeSequencer`, `BgSceneTransitionSm`, `TransitionState3` | `game/scene/` | The scene and area transition machines; Start skips the door corridor (`FieldTransition::skipCorridor`) and the boss-clear card (`FieldTransition::skipClearCard`) |
| `loadOverlay`, `stepCardLoadMachine`, `CardCheck` | `game/scene/level_load.h`, `game/scene/card_load_machine.h`, `game/scene/card_check.h` | START/DEMO/GAME into the stage slot; memory-card LOAD/SAVE pages and CRD residency; CRD's check page without its 11-frame hold, its port check, which a replay answers with the frame's result, and its card operation step, which a replay skips |
| `ContinueSave` | `game/scene/continue_save.h` | The title's Continue: the card's Tomba! 2 save written last (`Memcard::writtenAt`, else longest played), loaded through CRD's `CardLoad_openRead`/`CardLoad_verifyApply` |
| `AreaAutosave`, `card::` | `game/scene/area_autosave.h`, `game/scene/card_browser.h` | The autosave, armed by the field transition machine (`FieldTransition::step`), written after the next area machine init (`Engine::fieldRun` case 0, `Engine::submode1` machines 4-6) and in place of the game-over "Save?" prompt (`Engine::areaLoadState` state 3): the entry's start position, then CRD's save ops to the autosave's own file, the AREA slot restored (`restoreAreaSlot`) and the copy rotated by psxport's `CardAutosave`; CRD's browser block fields and the save file names |
| `SceneEvents`, `ParallaxBg`, `ModeStateArm` | `game/scene/` | Scene-event arms, the SOP parallax background, mode-state arms |
| `CutsceneFastForward` | `game/scene/cutscene_fast_forward.h` | Holding Square in a cutscene: the frame driver's pass count and the dialog box's page turns (FUN_8007D594, plan 0066) |
| `Sequencer` | `game/audio/sequencer*.cpp` | libsnd's per-VBlank sequencer and its channel leaves |
| `Sfx`, `AudioDispatch`, `MusicCoord`, `MusicList`, `SongSwitch` | `game/audio/` | Sound effects, field audio dispatch, music coordination, Sound Test and area BGM, the sequenced-song switcher (a tone under a pause sting resumes where it stopped) |
| `NativeMusic` | `game/audio/native_music.h`, `game/audio/native_audio.h` | The real-time SEP/VAB music player mixed into the SPU sink |
| `tomba::Audio` | `game/audio/audio.h` | The `TitleAudio`: mixes `NativeMusic`, names the song, plays a Sound Test entry |
| `CutsceneCamera`, `LookAngleBuilder` | `game/camera/` | The cutscene/free camera, its look builder, mode table and guest math |
| `LibcdDirCache`, `LibcdNative` | `game/cd/libcd_dir_cache.h`, `game/cd/libcd_native.h` | libcd's guest directory cache from host ISO9660 sectors; the file-table build |
| `EngineCdLoader` | `game/cd/engine_cd_loader.h` | The engine's disc loaders FUN_8008C1EC, FUN_8001DB8C, FUN_8001D940, FUN_8001DC40 |
| `tomba::EngineCd` | `game/cd/engine_cd.h` | The CD chokepoint overrides: streaming CdControl FUN_8001CE90, voice play/stop, deferred area music, slot-2 voice clips, CdInit callbacks |
| `tomba::TitleState` | `game/core/entry/title_state.h` | The `nativeState` port (section `tomba2.cd` v4): the boot cards' phase and SCEA frame, deferred area music and the scheduler's slot flags and contexts; refuses to save while a task is parked on a fiber or the LOGO movie plays; a load resumes the saved card, so a state past the boot runs the game pass instead of the SCEA card; a restore rebinds the stage/MODE/AREA overlay natives to the adopted images and forgets `DrawReplay`'s sample |
| `Inventory`, `ItemGrant`, `ItemText` | `game/items/` | Item collection and the give-and-flag the debug `item` and `items-all` commands use; `ItemText` reads `g_ItemText` (kind, name, note per item id) |
| `Math`, `Mtx`, `Trig`, `Rng`, `Bit` | `game/math/` | The GTE transform cluster, libgte matrix and trig leaves, the LFSR, flag bits |
| `Font`, `Panel`, `DialogGlyphs`, `UiSprite`, `OptionsPage`, `ItemsTab`, `SubscreenHint`, `DialogTextStream`, `labelText` | `game/ui/` | Guest-time UI ports: a guest name as a one-line host label (`label_text.h`), glyphs, panels (`panel_build.cpp` the 9-slice build, `panel_fill.cpp` its quads), dialog-box glyphs, 2D sprite writers, options, the field subscreen's hint box (`subscreen_hint.cpp`) and Items tab, whose selected suit shows and toggles its lent effects there (`items_tab.cpp`, `ModSettings::suitEffects`), dialog stream |
| `GameMenus` | `game/ui/game_menus.h` | Plan 0078: the game's own pause menu (`PauseMenu_step`, its page draw) and Options pages (`OptionsMenu_step`, Select Options draw) with the port's rows: "Drop out Charles" while Charles is joined, and the Extras page of `ModSettings::extras` on/off rows; retail rows, layout, sounds and clamps kept, cursor and page in guest RAM |
| `text_fonts` | `game/ui/text_fonts.h` | The 8x16, 8x8 and 16x16 text fonts of page (960, 256) as psxport outline fonts (plan 0207): glyph rectangles, codepoints, Noto Sans JP symbols and buttons |
| `Render` | `game/render/render.h`, `game/render/render_frame.cpp` | The per-Core render umbrella and the guest render orchestrators, overridden so every guest caller (GAME's submode frames, DEMO's attract frame) reaches `Render::frame`/`frameX`, GAME's page step G:8010810C, `Render::pageStep`, and A03's cart-ride draw 0x8010B328, `Render::ride`, and the door fade frames' draw M:8003FA1C, `Render::frameLists` |
| `OrderingTable`, `PacketPool` | `game/render/guest_ordering_table.h` | The guest OT and packet pool: link, reserve (the one overflow check before a native write), allocate, depth-to-bucket, `extremeDepth` |
| `ModelPacket`, `UnlitModelEmitter`, `LitModelEmitter`, `SwayModelEmitter` | `game/render/*model*` | The GT3/GT4 model list emitters and their shared steps |
| `OverlayGt3Gt4`, `OverlayGroundGt3Gt4` | `game/render/overlay_*gt3gt4.*` | The overlay scenery GT3/GT4 emitters |
| `PackedMesh`, `DropShadow` | `game/render/packed_mesh.h`, `game/render/drop_shadow.h` | The packed-mesh writer FUN_80027768 and the drop shadow FUN_8002AB5C |
| `ListCall` | `game/render/list_job.h` | The registers a model list emitter takes |
| `ObjectEffect` | `game/render/object_effect.h` | The dispatcher's per-object effect over an emitted packet span |
| `BackdropPlane` | `game/render/backdrop_plane.h` | A0E's boss arena waterfall plane FUN_80110CA4: its grid, reflection and haze band |
| `BackdropSprites` | `game/render/backdrop_sprites.h` | A0E's boss arena background sprites FUN_80111E14: seeded anchors stamped as scaled sprites |
| `GradientBackdrop` | `game/render/gradient_backdrop.h` | A0E's boss arena sky FUN_80114178: gouraud bands across the draw window |
| `LineStrip`, `AreaMap`, `ScaledSprites` | `game/render/line_strip.h`, `game/render/area_map.h`, `game/render/scaled_sprites.h` | A08's node strip and A02/A07's map+marker; the scaled sprite-record writer the FX sprite emitters stamp through |
| `CallSiteOwner` | `game/render/call_site_owner.h` | The guest object (and loop element) an update-block 2D call draws for, from its caller's registers per call site (`UpdateBlockDraws` pairing) |
| `ScreenFade`, `LetterboxBars`, `HudGaugeEmitter` | `game/render/screen_fade.h`, `game/render/letterbox_bars.h`, `game/render/hud_gauge_emitter.h` | The fade leaf FUN_8007E9C8, the cutscene letterbox FUN_80026864, the HUD gauge FUN_8004FD30 |
| `NodeXform`, `ObjModelView`, `QuadRtptSubmit`, `LibgpuDrawEnv` | `game/render/` | Node transforms, model-view setup, the shared quad submit, DRAWENV compile |
| `Cull`, `Visibility` | `game/render/cull.h`, `game/render/horizontal_visibility_cull.h` | Per-object cull and LOD, its enhancement-only objects queued at the draw; the one horizontal visibility test over the draw window |
| `CropLayers`, `GuestUiDraws` | `game/render/crop_layers.h`, `game/ui/guest_ui_draws.h` | The packets crop widescreen shows as UI: those the pool hands out inside a `uiDraw` native (HUD, font, dialog, panels, UI sprites, pause page), named per pass and per replay, and the text drawers' glyph packets with their font (`OutlineGlyphs`); guest-body UI draws wrapped for it, the HUD foot gauge and vitality gauge moved to the drawn picture's edge under a widening |
| `VitalityGauge` | `game/ui/vitality_gauge.h` | The vitality gauge's packets after FUN_80025934 draws them: the mirrored halves meet without a shared column (issue 0086); under the vector HP setting the ring, disc and segments drawn as host shapes at the output's resolution and the digit lettered through the digit outline fonts (plan 0070) |
| `OpenParts` | `game/render/open_parts.h` | Model parts retail left open (plan 0072): classifies a part by its edges and convex hull, closes a convex part with caps over its missing hull faces, drawn as host packets first in their buckets; never draws back faces |
| `GroundFootprint` | `game/render/ground_footprint.h` | The ground grid cells each area draws: every area's grid gather (and SOP's native prepass) gets the view triangle with its far corners opened by the draw window's width ratio and lengthened by the draw distance; A00's cell test (FUN_8013FAE0) draws every cell past retail's reach, and answers whether a world point's cell was drawn (the culls' draw-distance test) |
| widescreen | `game/render/wide_window.h`, `game/render/widescreen_margin_quad.h`, `game/render/wide_re_*.cpp` | The draw window and margin width, margin quads, retained-width libgpu leaves |
| `CameraLattice`, `DustField`, `FogModelEmitter`, `SubdividedGround` | `game/render/camera_lattice.h`, `game/render/dust_field.h`, `game/render/fog_model_emitter.h`, `game/render/subdivided_ground.h` | The camera-trailing point cube A08's rain and A0B/A04's dust and snow draw from; A04's and A05's fogged GT3/GT4 pairs; A03's ground GT4 with its near subdivisions; at widescreen it re-clips GTE-error records through `ViewClip` (`game/render/view_clip.h`), the records whose clipped packets would pass the packet pool's room (`PacketPool::fits`, the 0x8000 bytes A04's snow leaves) counted by `GroundClipTally` |
| `RopeBridgeDraw` | `game/render/rope_bridge_draw.h` | A00's rope bridge renderer FUN_801341E8: its mesh drawn wherever the object cull keeps the bridge, not only from the sectors retail frames it in |
| `OpenSea` | `game/render/open_sea.h` | Plan 0061's sea to the horizon (the shore water continued) and gradient sky in place of A00's backdrop grid, under `ModSettings::seaAndSky` |
| `GemModel` | `game/render/gem_model.h` | Plan 0071's gems as faceted solids lit from their own CLUT, under `ModSettings::solidObjects`: the records (`RecordList_draw` kinds 4-10) and spawned item actors (`Render_billboardCompose2`) |
| `FenceSlab` | `game/render/fence_slab.h` | Plan 0071's A00 fence records (`OverlayGroundGt3Gt4::emitGt4`) as slabs: the facing record's packet moved half the depth nearer and walls along its art's opaque edges, under `ModSettings::solidObjects` |
| `WaterSurface` | `game/render/water_surface.h` | Plan 0075's water owner: a resident area's water surface records (`OverlayGroundGt3Gt4::emitGt3`/`emitGt4`) each the guest's one packet shaded per pixel on its plane (psxport `SurfaceScene`/`SurfacePolygon`): swelling and slope-lit by the frame tick, with a drifting second caustic layer; falls flow down their records in two layers, foam swells; under `ModSettings::betterWater` |
| `BetterFire` | `game/render/better_fire.h` | Plan 0077's fire owner: A01's flame nodes (`FxSpriteAnchored` animated quads) cross-faded between the last two ticks' frames, their height blended in an in-between, with embers by the frame tick; host packets after the guest's in its slot; the sheet smoothed into replacement art with the cross-fade per phase (`baked`, dropped by `sync` with the setting), the flame swayed in rows (`sway`); under `ModSettings::betterFire` |
| `ReplayClock` | `game/render/replay_clock.h` | A guest counter (`kFrameTick`) read at a replay's fraction between the last real draw's value and memory's, for native draws that animate by it |
| `SunShadows`, `ShadowCasters` | `game/render/sun_shadows.h`, `game/render/shadow_casters.h`, `game/render/seaside_sun.h` | Plans 0069/0073: the seaside sun's shadow scene in area 0 under `ModSettings::sunShadows` (its camera built natively along the sun), its casters as GPU-resident meshes: the ground map once per area (reset by `Pool::setupViewScroll`) and each record `Render_cmdListDispatch` draws at its world matrix; `kSeasideSun` is the one sun direction the sea, sky and shadows share |
| `ShoreWater` | `game/render/shore_water.h` | The shore water records the ground emitter draws in A00, and their caustic strength at a sea point, for `OpenSea` |
| packet emitters | `game/render/fx_sprite_*`, `game/render/tile_grid_layer.h`, `game/render/sop_ground.h`, `game/render/rain_streaks.h`, `game/render/*walk*`, `game/render/perobj_*` | One port per remaining guest draw family |
| Tomba! 1 | `titles/tomba1/` | The second title, isolated from `game/`; `titles/tomba1/docs/codemap.md` |
| build | `CMakeLists.txt`, `cmake/port.cmake`, `titles/tomba1/cmake/` | `tomba2_port` (both titles), `tomba2_game`, `tomba1_runtime`, the tests and policy gate |
| launcher, provisioning | `bootstrap.py`, `tools/run.py`, `tools/provision.py` | The `external/psxport` fetch (`bootstrap.py`), the zero-argument launch on psxport `tools/port/launcher.py`, evidence images |
| agent tools | `tools/product_environment.py`, `tools/oracle_compare.py`, `tools/oracle_title.py`, `tools/picture_oracle.py`, `tools/title_prompts.py` | Headless launch environment, oracle comparison, picture checks, title prompts |

## Where new work goes

- A Tomba! 2 guest function replaced natively → the `game/` subsystem that owns it, declared through
  `NativeOverrideCatalog`, with its row in `docs/guest-addresses.md`.
- A draw owner → `game/render/` or `game/ui/`, registered in `tomba::Runtime::registerOverrides`; a model emitter is
  listed in `docs/draw-emitters.md`.
- Per-frame order, input, timing or the presentation fence → `game/core/frame/frame_driver.cpp`.
- Guest task scheduling → `game/core/sched/`.
- A developer command → `game/core/debug/`, applied at a frame boundary.
- Per-Game title state → `tomba::Session`.
- Anything Tomba! 1 → `titles/tomba1/`, never a Tomba! 2 owner.
- Anything every title shares → psxport, not here.

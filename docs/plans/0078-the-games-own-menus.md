---
id: 0078
title: The game's own menus carry the port's rows
status: in-progress
created: 2026-12-08
---

# 0078 — The game's own menus carry the port's rows

User, 2026-12-08: start work on the game's own menus (pause and options), move some RmlUi options
there, and add a co-op drop-out option to the game's own start
menu.

Tomba! 2's Start (pause) menu and its Options pages gain rows for port features, drawn in the game's own font, frame
and cursor and driven by the game's own input, sounds and clamps, so they look and feel retail. The RE is
tomba2-decomp `docs/notes/pause-and-options-menus.md` (re-frontier T2-M1); prior art is its `docs/prior-art.md`
"The game's own menus" (no Tomba! 2 menu mod exists; Perfect Dark's PC port puts its options inside the game's own
options menus, the model here).

## What the RE allows

Neither menu has a row table: both row counts are immediates in the step's clamp and the draw's loop, both draws
build their string arrays on the stack, and the pause menu's page is `g_MenuEntry + 3`. A row is added by owning
that page's step and draw, nothing else: the leaves (`Font_drawText`, `UiSprite_drawFixedDef152`, `UiSprite_quads`,
`Sfx_trigger`, `SongSwitch_play`, `OptionsPage_pushBackdrop`, `OptionsMenu_drawFooter`) stay the game's, at retail's
positions, colours and sounds; the other pages stay the guest's.

## Design

One title-owned owner, `GameMenus` (`game/ui/game_menus.h`), with no state of its own: the cursor (`g_MenuEntry`)
and the page (`sm[0x50]`) stay in guest RAM, so a replay and a save state carry them. The game's menu code reaches it
through four overrides (design reviewed by Fable, 2026-12-08), and it is the only place a port row is declared:

- `PauseMenu_step` (GAME `0x801084F8`): retail's three rows plus the port's (today one, "Drop out Charles", shown
  while Charles is joined). Up/Down move and clamp as retail (no wrap); Start/Circle and Cross on a retail row do
  exactly what retail does; Cross on a port row runs its action.
- `GuestUiDraws_pauseMainPage` (MAIN `0x8007EAE4`): the rows centred as `MenuText_centredColumn` centres them, the
  cursor at the selected row, and the nine-piece frame grown by 16 pixels per row past three (pieces 1, 3 and 7 move
  down, 4, 5 and 8 stretch). With three rows it is retail's draw.
- `OptionsMenu_drawTop` (MAIN `0x8007F104`): Select Options with five rows.
- `OptionsMenu_step` (MAIN `0x8007B45C`), wrapped: the guest's step runs every page but page 5; on page 0 Down from
  Controls moves to the fifth row, "Extras", after the guest's step drew the page, and the guest's own Cross opens
  page `entry + 1` = 5. Page 5 is the port's on/off page (Triangle there runs the guest's exit), laid out as
  retail's Controls page (label at x 0x40, rows 24 apart, "On / Off" with the chosen value in colour 3). The title's
  Options gets the same page.

Row text for a port row is written into the native's guest frame right before the drawer runs (as `HintWriter`
does), so the game's font, and the outline lettering every text glyph gets, draw it.

A replayed page step (`DrawReplay`) only draws: it takes no press and changes no setting.

### Settings stay single-owned

`ModSettings` (`game/core/entry/mod_settings.cpp`) keeps every setting. The Extras page's rows are
`ModSettings::extras()`, the first seven `TitleIntSetting` entries (same `Var`, id and saved key) the RmlUi Mods tab
used; they stay declared to psxport, so they are still clamped on load and saved in the one settings file. Left/Right
step a row through its `TitleIntSetting` without wrapping, as retail's value pages do, and save through `Mods::save`,
the path the Items tab's suit rows take; each reader reads its setting every frame, so a change applies live.

Per option:

| setting | where | why |
|---|---|---|
| Better water, Better fire, Open sea swim, Pits void out, Boss fights, Boss hit points | the game's Options → Extras only (`gameMenu`) | Tomba's own gameplay and look; the game's Options is reachable from the title menu and from pause |
| Co-op Charles | Extras and RmlUi | a controller choice players also look for in the host settings |
| Draw distance, Real sea and sky, Vector HP display, Sun shadows, 3D objects | RmlUi for now | a later step moves them the same way |
| suit effects | the Items tab (already in the game) and RmlUi | unchanged |
| resolution, ires, window, aspect, fps60 | RmlUi | framework/host options |

### Co-op drop-out

`player::Charles` gains `joined()` and `dropOut()`: drop-out is the same transition controller 2's Start makes
(`joined_ = false`, the node despawned by the next `Charles::frame`). Cross on "Drop out Charles" calls it and closes
the menu as Start does. Drop back in is pressing Start on controller 2, which already exists.

## Steps

1. RE and this plan. Done 2026-12-08 (tomba2-decomp `docs/notes/pause-and-options-menus.md`, re-frontier T2-M1,
   symbols in `config/symbols/main.txt`, prior art).
2. `GameMenus` with the Options page 0 "Extras" row and page 5. Done 2026-12-08, with step 3: the rows are one table
   (`ModSettings::extras`), so the page landed with all five.
3. The four gameplay/visual settings leave RmlUi (psxport `TitleIntSetting::gameMenu`, the Mods tab skips them);
   co-op stays in both. Done 2026-12-08.
4. The pause menu's port rows and "Drop out Charles". Done 2026-12-08.
5. Boss fights and Boss hit points (plan 0076) join Extras as its sixth and seventh rows. Five rows and their
   values fit above the footer (its ":Return" and ":Exit" at y 200), so the boss rows open a second Extras page: the
   page shown is the one holding the cursor, and Down from the fifth row turns to it. A row with no choice names shows its number in
   colour 3 where On / Off stand; Left and Right step it and hold at its ends, as they do an on/off row. Done
   2026-12-08.
6. Next: move the remaining Tomba settings (draw distance, real sea and sky, vector HP, sun shadows, 3D gems and
   fences) the same way, one row each, on the second Extras page.

Each step is shown with hidden runs at `ires=0`, `fps60=1`, sink 3840x2160, reaching the pause menu from the land
lane's layer-14 `town.state` over the control channel (`tap`, `step`, `pshot`); captures in `scratch/gamemenu/`
(`opt3/` the Options and Extras pages, `drop1/` the drop-out, `id/` the three-row pause page against main), reduced
to 960x540.

## All port options in the game's Options (2026-12-22)

Reports `20261220-210031` and `20261220-210407` (Fedora): the game's Options should hold every port option, in proper
categories with several levels of submenus. Having better fire in the game's menu and other extras in the RmlUi menu
is confusing: one was looked for in the other. So step 6 grows: every setting has one home, the game's Options,
grouped by category (picture, look, gameplay, co-op, controls), each category its own page. Goes with psxport plan 0237.

## One Options screen (2026-12-22, planned)

With the port's own menu drawn in the game's style (`assets/menu/`), the user finds settings split between it and the
Options pages counterintuitive, and likes the new menu's look. So the new menu is the one list:

- Options → Extras stays as a row and opens the port's menu; its own page (page 5) goes, with `ModSettings::extras()` and
  `TitleIntSetting::gameMenu`'s use here. Backing out of the menu returns to Options.
- The retail Options pages and the pause menu's "Drop out Charles" stay.
- The Items tab keeps its line on what the selected suit lends: a shortcut to the same settings.

Decided (2026-12-22, the user left the choice to us): the game's Options itself, from the pause menu and from the title,
opens the port's menu, so there is one Options screen. Steps:

1. The Extras row opens the menu, and its page goes. Built 2026-12-22 (`GameMenus::optionsStep`); psxport's
   `TitleIntSetting::gameMenu` has no user left and goes once no checkout sets it.
2. The retail settings become rows in the menu. Built 2026-12-22: Music, Sound effects, Voices, Speakers (a Sound page),
   Message speed (Gameplay) and Jump button (Controls; retail's Configuration). The player's settings file owns them, not
   the guest: `GameOptions::sync` writes the option block `0x800FB160` and its saved bytes, and runs retail's sound apply
   `FUN_80075D58`, whenever they differ, so loading a save no longer brings its own volumes back. Left out: Screen adjust
   (shifts the picture for a CRT, never saved) and Vibration (psxport drives no pad motor yet, so the row would do
   nothing; it comes with rumble).
3. Options, from the pause menu and from the title, opens the menu over the screen it was chosen on
   (`GameMenus::openOptions`), and the retail pages and the Extras row are gone. Built 2026-12-22. The title's attract
   timer waits while the menu is open.

Shown 2026-12-22 from the pause menu and the title: volumes, voices and speakers reach the option block and its saved
bytes and are kept in the settings file; the title waits behind the menu; with Jump button on Circle, Circle jumps.
Left: Vibration, with pad rumble. The Jump button row went with plan 0178 (2026-12-24): each action has its own button.

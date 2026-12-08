// game/ui/game_menus.h — the game's own pause menu and Options pages, with the port's rows in them (plan 0078).
//
// Retail's rows, positions, colours, sounds and clamps, from tomba2-decomp docs/notes/pause-and-options-menus.md;
// a port row is one entry in this owner's tables. The cursor (g_MenuEntry) and the page (task sm[0x50]) stay in guest
// RAM, so a replayed page step and a save state carry them; a replay only draws.
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

class GameMenus {
public:
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  // PauseMenu_step G:801084F8: retail's three rows, then the port's that are shown.
  static void pauseStep(Core *c);
  // GuestUiDraws_pauseMainPage: the rows, the cursor and the frame grown to fit them.
  static void pauseDraw(Core *c);
  // OptionsMenu_step: the guest's, but for page 0's fifth row (Extras) and page 5, the Extras page.
  static void optionsStep(Core *c);
  // OptionsMenu_drawTop: Select Options with the Extras row.
  static void optionsTopDraw(Core *c);
  static void extrasStep(Core &core, bool replaying);
  static void extrasDraw(Core &core);
};

} // namespace tomba

// game/ui/game_menus.h — the game's own pause menu with the port's rows, and what its Options opens (plan 0078).
//
// Retail's rows, positions, colours, sounds and clamps, from tomba2-decomp docs/notes/pause-and-options-menus.md;
// a port row is one entry in this owner's tables. The cursor (g_MenuEntry) stays in guest
// RAM, so a replayed page step and a save state carry it; a replay only draws.
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

class GameMenus {
public:
  static void registerOverrides(native::NativeOverrideCatalog &natives);
  // Options, from the pause menu or the title: the port's menu (assets/menu), over the screen it was chosen on.
  static void openOptions(Core &core);
  static bool optionsOpen(Core &core);

private:
  // PauseMenu_step G:801084F8: retail's three rows, then the port's that are shown.
  static void pauseStep(Core *c);
  // GuestUiDraws_pauseMainPage: the rows, the cursor and the frame grown to fit them.
  static void pauseDraw(Core *c);
};

} // namespace tomba

// The port's menu (assets/menu, plan 0173) from the game's own places: OPTIONS on the title's menu and an
// Options row in the pause menu. The game's own options page is no longer opened.
#pragma once

#include "mesh_draw.h"

class Core;

namespace tomba1 {

class OptionsMenu {
public:
  static bool installResident(const InstallOverride &install);
  // After the title's pad read, and TitleContinue's: OPTIONS stays on the title, whose idle timer waits for the menu.
  static void titleInput(Core &core);
  // The title's menu waits for a choice.
  static bool onTitle(Core &core);
  // The pause menu or the list Select opens is up.
  static bool pauseOpen(Core &core);

private:
  static void open(Core &core);
  static void pauseStep(Core *core);
  static void pauseDraw(Core *core);
};

} // namespace tomba1

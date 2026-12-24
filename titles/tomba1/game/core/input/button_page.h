// button_page.h — the Options page's button layouts, answered by the port's menu.
#pragma once

#include "mesh_draw.h"

#include <cstdint>

class Core;

namespace tomba1 {

// buttonConfigMenuStep (OPTSUB00 0x800E7960) turned through six button layouts. The player's keys and controller
// buttons now belong to named actions (controls.h), and a second layout under them would make those names wrong, so the
// row opens the port's menu, whose Controls page changes them, and the game's layout stays the first, which each boot
// sets.
class ButtonPage {
public:
  // Binds the page when OPTSUB00's content lands; true for any other image.
  static bool installOverlay(const InstallOverride &install, std::uint64_t content);

private:
  static void step(Core *core);
};

} // namespace tomba1

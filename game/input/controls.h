// controls.h — Tomba! 2's controls: keyboard and mouse, controller, and touch screen. docs/controls.md gives the
// reasons.
#pragma once

#include "key_layout.h"
#include "touch_layout.h"

#include <cstdint>

namespace tomba {

class Inventory;

// The action that opens the Items page's suit choices (ItemsTab), whose prompt names its key.
inline constexpr const char *kSuitChoicesAction = "t2_suit";

psx::input::KeyLayout keyLayout();
psx::input::TouchLayout touchLayout();
// The touch buttons that mean something now, a bit for each by its place in touchLayout().
std::uint32_t touchButtonsShown(const Inventory &inventory);

} // namespace tomba

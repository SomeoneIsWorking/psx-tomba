// controls.h — Tomba! 2's controls: keyboard and mouse, controller, and touch screen. docs/controls.md gives the
// reasons.
#pragma once

#include "key_layout.h"
#include "touch_layout.h"

namespace tomba {

// The action that opens the Items page's suit choices (ItemsTab), whose prompt names its key.
inline constexpr const char *kSuitChoicesAction = "t2_suit";

psx::input::KeyLayout keyLayout();
psx::input::TouchLayout touchLayout();

} // namespace tomba

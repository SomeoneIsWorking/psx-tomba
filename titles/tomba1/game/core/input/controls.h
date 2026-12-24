// controls.h — Tomba! 1's controls: keyboard and mouse, controller, and touch screen. docs/controls.md gives the
// reasons.
#pragma once

#include "host_input.h"
#include "key_layout.h"
#include "touch_layout.h"

#include <cstdint>

namespace tomba1 {

// Talk is a press of Square and Dash is Square held. L2, which the game never reads, marks Talk, so that PadMode gives
// it a press of its own while Dash is held.
inline constexpr std::uint16_t kTalkMark = psx::input::kButtonL2;
inline constexpr std::uint16_t kTalk = psx::input::kButtonSquare | kTalkMark;

psx::input::KeyLayout keyLayout();
psx::input::TouchLayout touchLayout();

} // namespace tomba1

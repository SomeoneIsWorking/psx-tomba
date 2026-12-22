#include "event_title.h"

#include "core.h"
#include "guest_widescreen_projection.h"
#include "r3000.h"
#include "resumable_guest_call.h"

#include <cstdint>

namespace tomba1 {
namespace {

using psx::cpu::kA0;
using psx::cpu::kRa;

// A tile's step (layer 8 type 1): e+5 its sub-state, e+0x10 its x and e+0x30 its x from the picture's centre, 16.16.
// Sub-state 0 sets it up; sub-state 1 waits, then takes its 30-frame speed from the distance to its place in the title.
constexpr std::uint32_t kStep = 0x8002DEC4u;
constexpr std::uint32_t kSubState = 0x05u;
constexpr std::uint32_t kX = 0x10u;
constexpr std::uint32_t kFromCentre = 0x30u;
// Where spawnEventTitle 0x8001E3EC starts a tile, 20 columns past the 320-column picture (0x800774F2); the tiles of
// event 1 start at Tomba instead.
constexpr std::uint32_t kStart = 180u << 16u;

void step(Core *core) {
  Core &c = *core;
  const std::uint32_t tile = c.r[kA0];
  const bool settingUp = c.mem_r8(tile + kSubState) == 0u;
  psx::cpu::callOriginalResumingToReturn(c, "EventTitle::step", kStep, c.r[kRa]);
  if (!settingUp || c.mem_r32(tile + kFromCentre) != kStart) {
    return;
  }
  const auto beyond = static_cast<std::uint32_t>(psx::present::frameWindows(c).drawn.right) << 16u;
  c.mem_w32(tile + kFromCentre, kStart + beyond);
  c.mem_w32(tile + kX, c.mem_r32(tile + kX) + beyond);
}

} // namespace

bool installEventTitle(const InstallOverride &install) {
  return install(kStep, "EventTitle::step", step);
}

} // namespace tomba1

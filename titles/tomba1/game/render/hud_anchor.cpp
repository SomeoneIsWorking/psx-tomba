#include "hud_anchor.h"

#include "core.h"
#include "hud_anchor_packets.h"
#include "packet_pool.h"
#include "r3000.h"
#include "resumable_guest_call.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace tomba1 {
namespace {

using psx::cpu::kRa;

// The flip 0x80016940 clears the table backwards (ClearOTagR, 0x328 entries) and draws it from its last entry.
constexpr std::uint32_t kOrderingTable = 0x1F8001E0u;
constexpr std::uint32_t kWalkStart = 0xC9Cu;
// The picture's centre column.
constexpr int kCentreColumn = 160;

// Where the ring of the touch stick ends, from the drawn picture's left edge, and where the lives start in theirs.
constexpr int kStickEnd = 132;
constexpr int kLivesStart = 8;

// One element drawer the HUD pass calls.
struct Element {
  std::uint32_t address = 0;
  const char *name = nullptr;
  // The gauges at the top left keep that corner beside the touch controls, which leave it free.
  psx::present::HudRow row = psx::present::HudRow::Other;
  bool besideStick = false; // it stands where the touch stick does, and moves to its right
};

constexpr std::array kElements{
    Element{.address = 0x8004E590u, .name = "HudAnchor::lives", .besideStick = true},
    Element{.address = 0x8004E714u, .name = "HudAnchor::points"},
    Element{.address = 0x8004E900u, .name = "HudAnchor::vitality", .row = psx::present::HudRow::Top},
    Element{.address = 0x8004EB10u, .name = "HudAnchor::item"},
    Element{.address = 0x8004ED80u, .name = "HudAnchor::weapon", .row = psx::present::HudRow::Top},
};

template <std::size_t Index> void drawAnchored(Core *core) {
  constexpr Element element = kElements[Index];
  Core &c = *core;
  const std::uint32_t first = c.mem_r32(PacketPool::kCursor);
  psx::cpu::callOriginalResumingToReturn(c, element.name, element.address, c.r[kRa]);
  const std::uint32_t walk = c.mem_r32(kOrderingTable) + kWalkStart;
  const psx::present::HudElementPackets packets{.first = first, .end = c.mem_r32(PacketPool::kCursor)};
  // The touch controls keep the gauges out of the margins the picture has.
  const int margin = psx::present::frameWindows(c).drawn.left;
  if (element.besideStick && margin > 0 && psx::present::hudMargins(c).left == 0) {
    const int stickEnd = kStickEnd - margin;
    psx::present::moveHudElement(c, walk, packets, std::max(0, stickEnd - kLivesStart));
    return;
  }
  psx::present::anchorHudElement(c, walk, packets, kCentreColumn, element.row);
}

template <std::size_t... Index> bool installAll(const InstallOverride &install, std::index_sequence<Index...>) {
  return (install(kElements[Index].address, kElements[Index].name, drawAnchored<Index>) && ...);
}

} // namespace

bool installHudAnchor(const InstallOverride &install) {
  return installAll(install, std::make_index_sequence<kElements.size()>{});
}

} // namespace tomba1

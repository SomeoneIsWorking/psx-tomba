#include "guest_ui_draws.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "frame/frame_driver.h"
#include "guest_call.h"
#include "hud_anchor_packets.h"
#include "native_dispatch.h"
#include "render/crop_layers.h"
#include "render/guest_ordering_table.h"
#include "vitality_gauge.h"

#include <cstdint>

namespace tomba {
namespace {

constexpr std::uint32_t kFootGauge = 0x80025744u;
constexpr std::uint32_t kVitalityGauge = 0x80025934u;
constexpr std::uint32_t kItemStrip = 0x80025B78u;
constexpr std::uint32_t kPauseMainPage = 0x8007EAE4u;
// The picture's centre column: a HUD element wholly on one side of it belongs to that edge.
constexpr int kCentreColumn = 160;

template <std::uint32_t Entry> void original(Core *c) {
  psx::cpu::callOriginalToReturn(*c, Entry, psx::cpu::ExecutionBudget::currentTurn(*c), __func__);
}

using Finish = void (*)(Core &, std::uint32_t, psx::present::HudElementPackets, int);

// The element at its authored 4:3 place, moved to the drawn picture's edge under a widening, then `Done` given its
// packets and the columns they moved.
template <std::uint32_t Entry, Finish Done = nullptr> void anchored(Core *c) {
  const render::PacketPool pool(*c);
  const std::uint32_t first = pool.cursor();
  original<Entry>(c);
  const std::uint32_t root = FrameDriver::otHead(*c);
  const psx::present::HudElementPackets element{.first = first, .end = pool.cursor()};
  const int dx = psx::present::anchorHudElement(*c, root, element, kCentreColumn);
  if constexpr (Done != nullptr) {
    Done(*c, root, element, dx);
  }
}

} // namespace

void GuestUiDraws::install(native::NativeOverrideCatalog &natives) {
  natives.declare(kFootGauge, "GuestUiDraws::footGauge", render::uiDraw<anchored<kFootGauge>>);
  natives.declare(
      kVitalityGauge, "GuestUiDraws::vitalityGauge", render::uiDraw<anchored<kVitalityGauge, VitalityGauge::finish>>);
  natives.declare(kItemStrip, "GuestUiDraws::itemStrip", render::uiDraw<original<kItemStrip>>);
  natives.declare(kPauseMainPage, "GuestUiDraws::pauseMainPage", render::uiDraw<original<kPauseMainPage>>);
}

} // namespace tomba

#include "guest_ui_draws.h"

#include "ai/boss_fight.h"
#include "boss_gauge.h"
#include "core.h"
#include "core/entry/session.h"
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
// The picture's centre column: a HUD element wholly on one side of it belongs to that edge.
constexpr int kCentreColumn = 160;

template <std::uint32_t Entry> void original(Core *c) {
  psx::cpu::callOriginalToReturn(*c, Entry, psx::cpu::ExecutionBudget::currentTurn(*c), __func__);
}

using Finish = void (*)(Core &, std::uint32_t, psx::present::HudElementPackets, int);

// What `draw` emits, anchored, then `done` given its packets and the columns they moved.
template <class Draw>
void anchorElement(Core &c, Draw draw, Finish done, psx::present::HudRow row = psx::present::HudRow::Other) {
  const std::uint32_t first = render::PacketPool(c).cursor();
  draw();
  const int dx = GuestUiDraws::anchorDrawn(c, first, row);
  if (done != nullptr) {
    done(c, FrameDriver::otHead(c), {.first = first, .end = render::PacketPool(c).cursor()}, dx);
  }
}

template <std::uint32_t Entry, Finish Done = nullptr, psx::present::HudRow Row = psx::present::HudRow::Other>
void anchored(Core *c) {
  anchorElement(
      *c,
      [c] {
        original<Entry>(c);
      },
      Done,
      Row);
}

// The player's gauge, then a boss fight's hit points in the same art at the right.
void vitalityGauge(Core *c) {
  const std::uint32_t block = c->r[psx::cpu::kA0];
  anchored<kVitalityGauge, VitalityGauge::finish, psx::present::HudRow::Top>(c);
  if (const auto gauge = sessionOf(c).bossFight.gauge(*c)) {
    anchorElement(
        *c,
        [c, block, gauge] {
          BossGauge::draw(*c, block, gauge->left, gauge->full);
        },
        VitalityGauge::finish);
  }
}

} // namespace

int GuestUiDraws::anchorDrawn(Core &c, std::uint32_t first, psx::present::HudRow row) {
  const psx::present::HudElementPackets element{.first = first, .end = render::PacketPool(c).cursor()};
  return psx::present::anchorHudElement(c, FrameDriver::otHead(c), element, kCentreColumn, row);
}

void GuestUiDraws::install(native::NativeOverrideCatalog &natives) {
  natives.declare(kFootGauge, "GuestUiDraws::footGauge", render::uiDraw<anchored<kFootGauge>>);
  natives.declare(kVitalityGauge, "GuestUiDraws::vitalityGauge", render::uiDraw<vitalityGauge>);
  natives.declare(kItemStrip, "GuestUiDraws::itemStrip", render::uiDraw<original<kItemStrip>>);
}

} // namespace tomba

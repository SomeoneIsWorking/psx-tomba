// game/ui/boss_gauge.cpp — BossGauge. See boss_gauge.h.
#include "ui/boss_gauge.h"

#include "core.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "ui/ui_sprite.h"

namespace tomba {
namespace {

constexpr std::uint32_t kLayouts = 0x8009D30Cu;     // per gauge layout: {def, x, y, flags} per segment
constexpr std::uint32_t kDefinitions = 0x80017334u; // sprite definitions by index
constexpr std::uint32_t kLayoutIndex = 10u;         // block byte: which layout
constexpr std::uint32_t kDefinitionBase = 0x3Cu;    // block word
constexpr std::uint32_t kFrameSize = 0x48u;
constexpr std::uint32_t kAttrs = 0x10u; // {flags, colour, u16 mode}
constexpr std::uint32_t kPlace = 0x18u; // {x, y, w, h}
constexpr std::uint32_t kDigitBase = 0x11u;
constexpr std::uint32_t kRing = 4u;
constexpr std::uint32_t kDisc = 3u;
constexpr std::uint16_t kSemi = 0x8000u;
constexpr std::int16_t kCentre = 0x20;
// The player's gauge is centred on column 32 of the 4:3 picture; this one on its mirror, 288.
constexpr std::int16_t kRightShift = 256;

constexpr const char *kOwner = "BossGauge::draw";

} // namespace

void BossGauge::draw(Core &core, std::uint32_t block, int left, int round) {
  psx::cpu::PreservedReturnAddress returnAddress(core);
  psx::cpu::GuestFrameScope frame(core, core.r[psx::cpu::kSp] - kFrameSize);
  const std::uint32_t attrs = core.r[psx::cpu::kSp] + kAttrs;
  const std::uint32_t place = core.r[psx::cpu::kSp] + kPlace;
  const std::uint32_t layout = core.mem_r32(kLayouts + (4u * core.mem_r8(block + kLayoutIndex)));
  const std::uint32_t defs = core.mem_r32(block + kDefinitionBase);
  const auto definition = [&core](std::uint32_t index) {
    return core.mem_r32(kDefinitions + (4u * index));
  };
  const auto at = [&core, place](std::int32_t x, std::int32_t y) {
    core.mem_w16(place, static_cast<std::uint16_t>(x));
    core.mem_w16(place + 2u, static_cast<std::uint16_t>(y));
  };
  core.mem_w8(attrs + 1u, 0);
  core.mem_w16(attrs + 2u, 0);
  core.mem_w16(place + 4u, 0);
  core.mem_w16(place + 6u, 0);
  for (int n = 0; n < round; ++n) {
    const std::uint32_t segment = layout + (4u * static_cast<std::uint32_t>(n));
    core.mem_w8(attrs, core.mem_r8(segment + 3u));
    at(kRightShift + core.mem_r8(segment + 1u), core.mem_r8(segment + 2u));
    const std::uint32_t empty = n < left ? 0u : 1u;
    psx::cpu::callGuestNow(
        core, kOwner, UiSprite::kQuads, place, definition(core.mem_r8(segment) + empty), defs, attrs);
  }
  at(kRightShift + kCentre, kCentre);
  core.mem_w8(attrs, 0);
  core.mem_w16(attrs + 2u, 0);
  psx::cpu::callGuestNow(
      core, kOwner, UiSprite::kCompose, place, definition(static_cast<std::uint32_t>(left) + kDigitBase), defs, attrs);
  core.mem_w16(attrs + 2u, kSemi);
  for (const std::uint32_t piece : {kRing, kDisc}) {
    psx::cpu::callGuestNow(core, kOwner, UiSprite::kQuads, place, definition(piece), defs, attrs);
  }
}

} // namespace tomba

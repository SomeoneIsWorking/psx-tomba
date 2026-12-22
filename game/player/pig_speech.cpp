#include "player/pig_speech.h"

#include "core.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "overrides/native_override_catalog.h"
#include "player/suit_abilities.h"

#include <lucent/log.h>

#include <cstdint>

namespace tomba {
namespace {

constexpr std::uint32_t kEventDone = 0x80040C00u; // (event)
constexpr std::uint32_t kSay = 0x80042354u;       // (1, line)
constexpr std::uint32_t kPigSpeechEvent = 0x23u;
constexpr std::uint32_t kNotUnderstood = 2u;         // the line said instead
constexpr std::uint32_t kAreasCleared = 0x800BFE56u; // one bit per area
constexpr std::uint16_t kVillageCleared = 0x80u;

constexpr GuestFrameSpill kSpills[] = {{31, 0x10}};
constexpr int kFrameBytes = 0x18;

bool speaks(Core &core, bool curedCounts) {
  const bool suit = SuitAbilities::has(core, SuitAbility::Speak);
  const bool cured = curedCounts && (core.mem_r16(kAreasCleared) & kVillageCleared) != 0u;
  lucent::debug("suits", "pig speech: suit {} cured {}", suit, cured);
  return suit || cured;
}

} // namespace

template <bool kCuredCounts> void PigSpeech::understood(Core *core) {
  const GuestFrame<kFrameBytes, 1> frame(core, kSpills);
  const bool heard = speaks(*core, kCuredCounts);
  if (heard) {
    psx::cpu::callGuestNow(*core, "PigSpeech::understood", kEventDone, kPigSpeechEvent);
  }
  core->r[2] = heard ? 1u : 0u;
}

template <bool kCuredCounts> void PigSpeech::line(Core *core) {
  const std::uint32_t said = core->r[4] & 0xFFu;
  const GuestFrame<kFrameBytes, 1> frame(core, kSpills);
  psx::cpu::callGuestNow(*core, "PigSpeech::line", kSay, 1u, speaks(*core, kCuredCounts) ? said : kNotUnderstood);
}

void PigSpeech::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A07", 0x80130CF8u, "PigSpeech::understood", &understood<true>);
  natives.declareOverlay("A07", 0x80130D44u, "PigSpeech::understoodInSuit", &understood<false>);
  natives.declareOverlay("A07", 0x80130D80u, "PigSpeech::line", &line<true>);
  natives.declareOverlay("A07", 0x80130DD8u, "PigSpeech::lineInSuit", &line<false>);
}

} // namespace tomba

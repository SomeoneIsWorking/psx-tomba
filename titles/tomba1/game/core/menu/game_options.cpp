#include "game_options.h"

#include "config_var.h"
#include "context.h"
#include "core.h"
#include "guest_call.h"

#include <lucent/log.h>

#include <array>
#include <cstdint>

namespace tomba1 {
namespace {

// The game's defaults (its first task, 0x80019844).
psx::config::Var<long> cvMessageSpeed("PSXPORT_TOMBA1_MESSAGE_SPEED", 1, psx::config::kSaved);
psx::config::Var<long> cvMono("PSXPORT_TOMBA1_MONO", 0, psx::config::kSaved);
const psx::config::Registration kRegistration{cvMessageSpeed, cvMono};

const std::array<const char *, 3> kSpeeds{"Slow", "Normal", "Fast"};
const std::array<const char *, 2> kSpeakers{"Stereo", "Mono"};
constexpr psx::config::SteppedRange kSpeedRange{.min = 0, .max = 2, .step = 1};
constexpr psx::config::SteppedRange kSpeakerRange{.min = 0, .max = 1, .step = 1};

const std::array<psx::game::TitleIntSetting, 2> kSettings{{
    {.id = "message_speed",
     .label = "Message speed",
     .unit = "",
     .var = &cvMessageSpeed,
     .range = kSpeedRange,
     .labels = kSpeeds,
     .preset = psx::game::presetLeftAlone()},
    {.id = "speakers",
     .label = "Speakers",
     .unit = "",
     .var = &cvMono,
     .range = kSpeakerRange,
     .labels = kSpeakers,
     .preset = psx::game::presetLeftAlone()},
}};

constexpr std::uint32_t kMessageSpeed = 0x8009C9E4u;
constexpr std::uint32_t kMono = 0x8009E450u;
constexpr std::uint32_t kSsSetMono = 0x80073B00u;
constexpr std::uint32_t kSsSetStereo = 0x80073B14u;
// The tasks that run once the first one has set the defaults.
constexpr std::uint32_t kTitleTask = 0x80019844u;
constexpr std::uint32_t kGameMainTask = 0x8001A51Cu;

bool started(const Context &title) {
  for (std::size_t slot = 0; slot < kTaskSlotCount; ++slot) {
    if (title.tasks.entry(slot) == kTitleTask || title.tasks.entry(slot) == kGameMainTask) {
      return true;
    }
  }
  return false;
}

} // namespace

std::span<const psx::game::TitleIntSetting> GameOptions::settings() {
  return kSettings;
}

void GameOptions::follow(Core &core) {
  if (!started(context(core))) {
    return;
  }
  const auto speed = static_cast<std::uint8_t>(kSpeedRange.clamp(cvMessageSpeed.get()));
  if (core.mem_r8(kMessageSpeed) != speed) {
    lucent::info("game-options", "message speed: {} -> {}", core.mem_r8(kMessageSpeed), speed);
    core.mem_w8(kMessageSpeed, speed);
  }
  const auto mono = static_cast<std::uint8_t>(kSpeakerRange.clamp(cvMono.get()));
  if (core.mem_r8(kMono) != mono) {
    lucent::info("game-options", "mono: {} -> {}", core.mem_r8(kMono), mono);
    core.mem_w8(kMono, mono);
    psx::cpu::callGuestNow(core, __func__, mono != 0u ? kSsSetMono : kSsSetStereo);
  }
}

} // namespace tomba1

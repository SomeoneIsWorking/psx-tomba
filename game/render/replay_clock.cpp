// game/render/replay_clock.cpp — ReplayClock. See replay_clock.h.
#include "replay_clock.h"

#include "core.h"
#include "entry/session.h"
#include "replay_frame.h"

namespace tomba::render {
namespace {

// Ticks one interval spans at most: two fields for each of its in-betweens and its own frame.
constexpr std::uint16_t kLongestStep = 2u * (psx::present::ReplayFrame::kMaxInBetweens + 1);

} // namespace

double ReplayClock::ticks(Core &core) {
  const std::uint16_t clock = core.mem_r16(address_);
  const std::optional<float> t = sessionOf(&core).drawReplay.frame().replaying();
  if (!t) {
    last_ = clock;
    return clock;
  }
  if (!last_) {
    return clock;
  }
  const auto step = static_cast<std::uint16_t>(clock - *last_);
  if (step > kLongestStep) {
    return clock;
  }
  return static_cast<double>(*last_) + static_cast<double>(step) * static_cast<double>(*t);
}

PlayClock::Moment PlayClock::now(Core &core) {
  const std::uint16_t tick = core.mem_r16(kFrameTick);
  const bool held = core.mem_r8(kPageGate) != 0u;
  std::uint16_t step = held || !last_ ? 0u : static_cast<std::uint16_t>(tick - *last_);
  if (step > kLongestStep) {
    step = 1u; // the field was not drawn in between
  }
  const float share = held ? 1.0f : sessionOf(&core).drawReplay.frame().replaying().value_or(1.0f);
  const double ticks = played_ + (static_cast<double>(step) * static_cast<double>(share));
  if (!sessionOf(&core).drawReplay.frame().replaying()) {
    played_ = ticks;
    last_ = tick;
  }
  return {.ticks = ticks, .share = share, .held = held};
}

} // namespace tomba::render

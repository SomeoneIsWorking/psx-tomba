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

} // namespace tomba::render

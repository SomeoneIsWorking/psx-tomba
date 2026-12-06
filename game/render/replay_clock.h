// game/render/replay_clock.h — a guest counter a native draw reads between its ticks.
#pragma once

#include <cstdint>
#include <optional>

class Core;

namespace tomba::render {

// The engine's u16 frame tick in the scratchpad (tomba2-decomp docs/notes/gem-records.md).
inline constexpr std::uint32_t kFrameTick = 0x1F80017Cu;

// A u16 counter advanced at the fraction a replay draws: a replay runs ahead of its tick's real draw, so it counts
// from the last real draw's value. A step longer than an interval spans (the draw skipped frames) is not blended.
class ReplayClock {
public:
  explicit ReplayClock(std::uint32_t address) : address_(address) {}
  // The counter, fractional inside a replay; it wraps with the guest's at 65536.
  [[nodiscard]] double ticks(Core &core);

private:
  std::uint32_t address_;
  std::optional<std::uint16_t> last_;
};

} // namespace tomba::render

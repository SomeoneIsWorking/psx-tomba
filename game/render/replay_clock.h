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

// GAME's page gate: 0 play, 1 the pause menu over the field draw, 2 and up a page that holds the field draw off
// (tomba2-decomp docs/notes/field-subscreen.md). While it is not 0 nothing updates, though the frame tick runs on.
inline constexpr std::uint32_t kPageGate = 0x1F800136u;

// The frame ticks the game played, fractional inside a replay: it stands still while a page holds the game.
class PlayClock {
public:
  // What to draw at: ticks played, the share of the current tick that has passed (1 outside a replay), and whether a
  // page holds the game.
  struct Moment {
    double ticks;
    float share;
    bool held;
  };
  [[nodiscard]] Moment now(Core &core);

private:
  double played_ = 0.0;               // at the last real draw
  std::optional<std::uint16_t> last_; // the frame tick there
};

} // namespace tomba::render

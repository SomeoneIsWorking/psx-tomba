// game/render/better_lava.h — BetterLava: A01's lava floor drawn from noise in its pictures' likeness (plan 0183).
#pragma once

#include "emit_memory.h"
#include "guest_ordering_table.h"
#include "replay_clock.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace tomba::render {

// The floor's guest vertices sway a step a draw, under the pause menu too, and its eight pictures change every third.
// This draws the same grid with psxport's LavaShade: one pattern across the whole floor, a guest cell to a tile, that
// changes and scrolls at the pictures' pace, with the sway and the pattern moving on every presented picture and
// standing still while a page holds the game.
class BetterLava {
public:
  static constexpr std::size_t kVertices = 0x3B;
  // The angles the guest's vertices sway by on this draw.
  using Angles = std::array<std::uint16_t, kVertices>;

  static Angles angles(const psx::present::EmitMemory &memory);
  // The floor in the walk right after `packet`, by the GTE's view.
  void
  draw(const psx::present::EmitMemory &memory, const OrderingTable &table, std::uint32_t packet, const Angles &angles);

private:
  // Each vertex's angle now, unrounded.
  std::array<double, kVertices> sway(const Angles &angles, const PlayClock::Moment &moment, bool replaying);

  PlayClock clock_;
  std::optional<Angles> last_;           // the guest's angles at the last real draw
  std::array<double, kVertices> swayed_; // and this floor's
};

} // namespace tomba::render

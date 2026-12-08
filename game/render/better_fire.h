// game/render/better_fire.h — BetterFire: the game's flames drawn smoother, with embers (plan 0077).
#pragma once

#include "emit_memory.h"
#include "replay_clock.h"

#include <cstdint>
#include <optional>
#include <unordered_map>

namespace tomba::render {

// A01's flames (tomba2-decomp docs/notes/fire.md) are effect nodes whose animated-quads draw stamps one flipbook frame
// a tick, its height re-rolled each tick. Under the setting each draw is a cross-fade of the last two ticks' frames at
// a phase a quarter tick behind the guest's, so every present mixes two frames equally, its height blended between
// ticks in an in-between, and embers rise from it: pure functions of the frame tick and the node, sized by the
// flame's projected size.
class BetterFire {
public:
  struct Flame {
    std::uint32_t node;
    std::uint32_t records;                  // this tick's frame
    std::optional<std::uint32_t> earlier;   // the frame the last tick's draw stamped, when it is the same flame
    float weight;                           // this tick's frame's share
    std::int32_t yScale;                    // the scale pair's height, blended in an in-between
    std::optional<std::uint16_t> firstTick; // the frame tick it was first drawn at, when that draw was seen
  };
  // The flame `node` draws with `records` this tick, when it is one; a real draw notes it.
  [[nodiscard]] std::optional<Flame>
  flame(const psx::present::EmitMemory &memory, std::uint32_t node, std::uint32_t records);
  // After the guest packet at `packet` (in `ot`) stamped `flame.records`: its share, the earlier frame's and the
  // embers, as host packets after it in its slot. `scaleX` is the stamp's published width scale.
  void dress(const psx::present::EmitMemory &memory,
             const Flame &flame,
             std::uint32_t packet,
             std::uint32_t ot,
             std::int32_t scaleX);

private:
  struct Note {
    std::uint32_t update;  // the node's update routine
    std::uint32_t table;   // its frame table
    std::uint32_t records; // the frame it stamped
    std::int32_t yScale;
    std::uint16_t firstTick;
  };
  using Notes = std::unordered_map<std::uint32_t, Note>;
  [[nodiscard]] const Notes *earlierNotes(std::uint16_t tick) const;
  struct Embers {
    std::uint32_t root;   // the ordering table's root
    std::uint32_t packet; // the flame's guest packet, which they follow in its slot
    std::uint32_t shade;  // the flame's colour as the guest shaded it
    std::int32_t scaleX;
  };
  void embers(const psx::present::EmitMemory &memory, const Flame &flame, const Embers &embers);

  Notes noting_;   // the real draw at notingTick_
  Notes previous_; // the real draw before it
  std::optional<std::uint16_t> notingTick_;
  ReplayClock clock_{kFrameTick};
};

} // namespace tomba::render

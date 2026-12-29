// game/render/better_fire.h — BetterFire: the game's flames replaced by fire drawn from noise (plan 0077).
#pragma once

#include "emit_memory.h"
#include "frame_record.h"
#include "replay_clock.h"
#include "scaled_sprites.h"

#include <cstdint>
#include <optional>
#include <unordered_map>

class Core;

namespace tomba::render {

// The game's fire is flipbooks of flame cells (tomba2-decomp docs/notes/fire.md): A01's and A06's flames are effect
// nodes, and A01's flying pigs' objects, whose animated-quads draw stamps one frame a tick, and the rest (the Flame
// Pig's fire, Tomba burning) are sprite flipbooks the scaled-sprite writer stamps. Under the setting each stamp of a
// fire cell is drawn as nothing, and a psxport FlameShade over a bound polygon after it in its slot draws fire in its
// place: noise rising through a teardrop (a ball for a one-shot burst), coloured by the cell's own CLUT, with sparks.
// Where it stands, how big it is and how long it has burned come from the guest; its motion comes from the ticks the
// game played, fractional in an in-between, so it moves smoothly at any rate and stands still under the pause menu.
// With depth on, it is drawn after the walls over it and hidden only where they are nearer
// (psx::present::DepthOrder::Tested).
class BetterFire {
public:
  // How much nearer than its anchor a fire's depth is tested: this many of its half widths, and view units.
  struct Reach {
    float widths;
    float nearer;
  };
  struct Flame {
    std::uint32_t node;
    std::uint32_t records; // this tick's frame
    std::int32_t xScale;   // the scale pair it is stamped with: steady where the guest re-rolls it, blended in-between
    std::int32_t yScale;
    psx::present::FlameShade::Shape shape;
    float life;          // psx::present::FlameShade::life
    bool crawls = false; // the slime's, which passes behind railings
  };
  // The flame `node` draws with `records` at `scales` (u16 width, u16 height) this tick, when it is one; a real draw
  // notes it.
  [[nodiscard]] std::optional<Flame>
  flame(const psx::present::EmitMemory &memory, std::uint32_t node, std::uint32_t records, std::uint32_t scales);
  // After the guest packet at `packet` (in `ot`) stamped `flame.records` around the anchor: drawn as fire instead.
  void dress(const psx::present::EmitMemory &memory, const Flame &flame, std::uint32_t packet, std::uint32_t ot);
  // After ScaledSprites stamped `stamp.records` into packets from `packet` on: when they are a frame of one of the
  // game's fire flipbooks, its additive cells are drawn as one fire over them instead.
  void dressSprites(const psx::present::EmitMemory &memory, const ScaledSprites::Stamp &stamp, std::uint32_t packet);

private:
  struct Note {
    std::uint32_t update; // the node's update routine
    std::int32_t xScale;
    std::int32_t yScale;
    double lit; // PlayClock ticks it was first drawn at
  };
  using Notes = std::unordered_map<std::uint32_t, Note>;
  [[nodiscard]] const Notes *earlierNotes(std::uint16_t tick) const;
  // The fire `shade` over the bound of its flame space, after `packet` in the slot of `root`, as `site`'s draw; tested
  // `reach` nearer than its anchor.
  void draw(const psx::present::EmitMemory &memory,
            psx::present::FlameShade shade,
            const GtePlace &anchor,
            std::uint32_t root,
            std::uint32_t packet,
            std::uint32_t site,
            const Reach &reach);

  Notes noting_;   // the real draw at notingTick_
  Notes previous_; // the real draw before it
  std::optional<std::uint16_t> notingTick_;
  PlayClock clock_;
};

} // namespace tomba::render

// game/render/better_fire.h — BetterFire: the game's flames drawn smoother, with embers (plan 0077).
#pragma once

#include "emit_memory.h"
#include "replay_clock.h"
#include "texture_replacements.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

class Core;

namespace tomba::render {

// A01's and A06's flames (tomba2-decomp docs/notes/fire.md) are effect nodes whose animated-quads draw stamps one
// flipbook frame a tick (A06's held two), their scale pair changed each tick. Under the setting each draw is a
// cross-fade of the last two ticks' frames at a phase a quarter tick behind the guest's, so every present mixes two
// frames equally, its height blended between ticks in an in-between, and embers rise from it: pure functions of the
// frame tick and the node, sized by the flame's projected size. Where the flames' sheet can be read (one upload, every
// CLUT entry it uses semi-transparent), its cells are smoothed into replacement art with the cross-fade baked in, one
// image per phase of the logic frame, so the guest's own packet draws both frames and no second packet is needed.
class BetterFire {
public:
  struct Flame {
    std::uint32_t node;
    std::uint32_t records;                // this tick's frame
    std::optional<std::uint32_t> earlier; // the frame the last tick's draw stamped, when it is the same flame
    float weight;                         // this tick's frame's share
    std::int32_t xScale;                  // the scale pair, blended in an in-between
    std::int32_t yScale;
    std::uint32_t hold;                     // ticks its kind holds a frame
    std::uint32_t shown;                    // real ticks this frame has shown, this one included
    std::optional<std::uint16_t> firstTick; // the frame tick it was first drawn at, when that draw was seen
    bool baked;                             // its sheet's art draws the cross-fade
  };
  // At a frame boundary: the art goes with the setting.
  void sync(Core &core);
  // The art moments of the held flames the last draw run stamped (GameRuntime::artMoments).
  [[nodiscard]] std::span<const psx::present::ArtMoment> artMoments() const {
    return moments_;
  }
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
    std::int32_t xScale;
    std::int32_t yScale;
    std::uint32_t shown;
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
  // The guest packet at `packet` cut into rows across its height, each shifted by a wave of the frame tick: the packet
  // becomes the top row and the rest follow it in its slot. `unitPixels` is the stamp's pixels per frame unit.
  void sway(const psx::present::EmitMemory &memory,
            const Flame &flame,
            std::uint32_t root,
            std::uint32_t packet,
            float unitPixels);
  // Whether the art for the sheet `table`'s frames lie on stands, made on a real draw when it does not.
  [[nodiscard]] bool baked(const psx::present::EmitMemory &memory, std::uint32_t table, std::uint32_t hold, bool make);
  // The held flame's packet draws its art at its own progress through the frame, `t` of the way into this tick.
  void nameMoment(const Flame &flame, std::uint32_t packet);
  void dropArt(Core &core);

  static constexpr std::size_t kSheetFrames = 8; // the flame script's frames 0-7
  struct Sheet {
    psx::present::TextureReplacements::Art key;    // its upload, mode and CLUT, no pixels
    std::array<std::uint32_t, kSheetFrames> cells; // each frame's first texel, u | v << 8, in frame order
    std::uint32_t hold;
  };
  std::optional<Sheet> sheet_;
  std::optional<std::uint64_t> refused_; // the upload whose sheet could not be read, not tried again

  Notes noting_;   // the real draw at notingTick_
  Notes previous_; // the real draw before it
  std::optional<std::uint16_t> notingTick_;
  // The draw run the moments are of: its frame tick and, in a replay, its t.
  std::optional<std::pair<std::uint16_t, std::optional<float>>> run_;
  float runMoment_ = 1.0f;
  std::vector<psx::present::ArtMoment> moments_; // ascending by packet
  ReplayClock clock_{kFrameTick};
};

} // namespace tomba::render

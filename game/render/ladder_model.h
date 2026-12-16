// game/render/ladder_model.h — LadderModel: a ladder's flat ground quad drawn as round rails and rungs (plan 0071).
#pragma once

#include "emit_memory.h"
#include "ground_card.h"

#include <cstdint>
#include <vector>

namespace tomba::render {

// A00's ladders are back-to-back ground GT4 pairs with cutout art (tomba2-decomp docs/notes/a00-fences.md). The art's
// columns that run its whole height are rails and the rows across the rest are rungs; each becomes a textured
// cylinder on the card's plane, wrapping its own texels around it. The record's packet stays, inside the cylinders.
class LadderModel {
public:
  struct Draw {
    std::uint32_t record; // the ground GT4 record
    std::uint32_t packet; // its packet, linked into `bucket`
    std::uint32_t end;    // the pool past the packet
    std::uint32_t ot;     // the ordering table's base
    std::uint32_t bucket;
  };
  // Whether `record` carries ladder art.
  [[nodiscard]] static bool isLadder(const psx::present::EmitMemory &memory, std::uint32_t record);
  // The rails and rungs after the record's packet; returns the pool past them.
  std::uint32_t draw(const psx::present::EmitMemory &memory, const Draw &draw);

private:
  // A run of the art's texels a cylinder wraps: along `t` for a rail (across s0..s1), along `s` for a rung.
  struct Bar {
    bool rail = false;
    int across0 = 0; // the run across the bar, texels: s for a rail, t for a rung
    int across1 = 0;
    int along0 = 0; // its length, texels: t for a rail, s for a rung
    int along1 = 0;
  };
  struct Shape {
    GroundCard::Art art;
    CardTexels texels;
    std::vector<Bar> bars;
  };
  // The art's bars, rebuilt when its texels or CLUT change in VRAM.
  const std::vector<Bar> &bars(Core &core, const GroundCard::Art &art);

  std::vector<Shape> shapes_;
};

} // namespace tomba::render

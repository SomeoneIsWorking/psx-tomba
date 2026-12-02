// game/render/fence_slab.h — FenceSlab: a fence's flat ground quad drawn as a slab with depth (plan 0071).
#pragma once

#include "emit_memory.h"

#include <array>
#include <cstdint>
#include <vector>

namespace tomba::render {

// A00's fence art (tomba2-decomp docs/notes/a00-fences.md) is a pair of back-to-back ground GT4 records; the one
// facing the eye becomes the slab's face half its thickness nearer, and walls along its art's opaque edges join it
// to the hidden face, each wall textured with the art's edge texels.
class FenceSlab {
public:
  struct Draw {
    std::uint32_t record; // the ground GT4 record
    std::uint32_t packet; // its packet, linked into `bucket`
    std::uint32_t end;    // the pool past the packet
    std::uint32_t ot;     // the ordering table's base
    std::uint32_t bucket;
  };
  // Whether `record` carries fence art.
  [[nodiscard]] static bool isFence(const psx::present::EmitMemory &memory, std::uint32_t record);
  // The slab in place of the record's packet; returns the pool past the walls it adds.
  std::uint32_t draw(const psx::present::EmitMemory &memory, const Draw &draw);

private:
  struct Art {
    std::uint16_t clut = 0;
    std::uint16_t page = 0;
    std::uint8_t u0 = 0;
    std::uint8_t v0 = 0;
    std::uint8_t u1 = 0;
    std::uint8_t v1 = 0;
  };
  // An edge between an opaque texel and a clear one, in texels from the art's corner; `opaque` is the texel the wall
  // takes its colour from, along the edge.
  struct Edge {
    std::array<double, 2> from;
    std::array<double, 2> to;
    std::array<double, 2> outward;
    std::array<std::uint8_t, 2> uvFrom;
    std::array<std::uint8_t, 2> uvTo;
  };
  // The art's edges, rebuilt when its texels or CLUT change in VRAM.
  const std::vector<Edge> &edges(Core &core, const Art &art);

  std::vector<std::uint16_t> texels_;
  std::vector<Edge> edges_;
};

} // namespace tomba::render

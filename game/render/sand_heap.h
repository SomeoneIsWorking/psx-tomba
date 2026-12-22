// game/render/sand_heap.h — SandHeap: the sand under the sorting room's chute as a heap, under
// ModSettings::solidObjects (plan 0166).
#pragma once

#include "emit_memory.h"

#include <cstdint>

namespace tomba::render {

// Retail closes the chute's opening (A02) with five flat, one-texel ground records at one height. Each is cut finer,
// raised to one heap over all five, and drawn in the pit's own sand art.
class SandHeap {
public:
  struct Draw {
    std::uint32_t record; // the ground record, a GT4 when `quad`
    bool quad;
    std::uint32_t end; // the pool past the record's packet
    std::uint32_t ot;  // the ordering table's base
    std::uint32_t bucket;
  };
  [[nodiscard]] static bool isFace(const psx::present::EmitMemory &memory, std::uint32_t record);
  // The heap's part over the record; returns the pool past it.
  static std::uint32_t draw(const psx::present::EmitMemory &memory, const Draw &draw);
};

} // namespace tomba::render

// game/world/ground_map.h — the area's ground map (g_GroundMap, tomba2-decomp `a00-sea-and-water.md`): s16 columns,
// s16 rows, then one s16 slot per cell (column * rows + row, -1 none); a slot, at map + 4 * slot, is a counts word (GT3
// in bits 0-7, GT4 in 16-23) and the GT3 then GT4 records, in world space.
#pragma once

#include "core.h"
#include "render/model_packet.h"

#include <cstdint>
#include <unordered_set>

namespace tomba {

class GroundMap {
public:
  static constexpr std::uint32_t kPointer = 0x800ECF78u;

  // `visit(record, shape)` for each record of every slot the map lists, each slot once.
  template <typename Visit> static void forEachRecord(Core &core, Visit visit) {
    const std::uint32_t map = core.mem_r32(kPointer);
    const std::int32_t cells = core.mem_r16s(map) * core.mem_r16s(map + 2u);
    std::unordered_set<std::int32_t> seen;
    for (std::int32_t cell = 0; cell < cells; ++cell) {
      const std::int32_t slot = core.mem_r16s(map + 4u + (static_cast<std::uint32_t>(cell) * 2u));
      if (slot < 0 || !seen.insert(slot).second) {
        continue;
      }
      const std::uint32_t at = map + (static_cast<std::uint32_t>(slot) * 4u);
      const std::uint32_t counts = core.mem_r32(at);
      std::uint32_t record = at + 4u;
      for (std::uint32_t n = 0; n < (counts & 0xFFu); ++n, record += render::kModelGt3.recordBytes) {
        visit(record, render::kModelGt3);
      }
      for (std::uint32_t n = 0; n < ((counts >> 16u) & 0xFFu); ++n, record += render::kModelGt4.recordBytes) {
        visit(record, render::kModelGt4);
      }
    }
  }
};

} // namespace tomba

// The overhead rooms (areas 2 and 5, sections drawn from above): one painted map picture in RAM, of which the guest
// copies the 384 columns around its camera into VRAM and draws them as two sprites. The canvas shows more columns than
// that, so the rest of the map is drawn beside them, and the people on it past the 320-column picture too.
#pragma once

#include "mesh_draw.h"

#include <cstdint>
#include <optional>

class Core;

namespace tomba1 {

class OverheadRoom {
public:
  // Screen columns [left, right).
  struct Columns {
    std::int32_t left = 0;
    std::int32_t right = 0;
  };

  // Binds the map and sprite drawers when `content` is an overlay with overhead rooms; false when refused.
  static bool install(const InstallOverride &install, std::uint64_t content);

  // The columns the whole map covers on the screen, its window placed by the map entity's x record; none without a map.
  static std::optional<Columns> mapColumns(Core &core, std::uint32_t entity);
};

} // namespace tomba1

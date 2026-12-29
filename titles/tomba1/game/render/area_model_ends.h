// A room model's ends carried on past its first or last block under a widening (issue 0017). The model stops where
// the 4:3 camera stops; at a room end the margin past it showed the clear colour. Once per model and end, one extra
// block in the model's own format continues every outward free edge of the end's ground, risers and tile cards
// along x with their own texture tiling, and is listed with the end's blocks so drawAreaModelList draws it.
// A room of one block is shown whole; its front wall is carried on instead (FrontWall).
// Approach and rules from Tombi-Decomp's port (afsenovilla, MIT, port2/runtime/ws_edge.c).
#pragma once

#include "area_model_polygons.h"
#include "guest_widescreen_projection.h"

#include <array>
#include <cstdint>
#include <vector>

class Core;

namespace tomba1 {

class AreaModelEnds {
public:
  // After the link listed this frame's blocks of the room model at `model`: while one of an enabled end's four
  // outermost blocks is listed, lists those four and the end's extra block.
  void list(Core &core, std::uint32_t model, const psx::present::HorizontalMargins &margins);

  // Whether the listed room's left (0) or right (1) end goes on past its model.
  [[nodiscard]] bool carriesOn(std::size_t end) const {
    return ends_.at(end).carried;
  }

private:
  struct End {
    std::uint64_t key = 0;
    std::uint32_t quads = 0;
    bool carried = false;
  };

  void build(Core &core, std::uint32_t model, int side, int reach, End &end);
  // The same for a room of one block (FrontWall).
  void buildWall(Core &core, std::uint32_t model, int side, int reach, End &end);
  static void store(Core &core, int side, const ModelBlock &block);

  std::array<End, 2> ends_{};
};

} // namespace tomba1

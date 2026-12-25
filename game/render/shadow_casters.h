// game/render/shadow_casters.h — what casts the sun's shadows (plan 0073), as meshes the shadow map keeps on the GPU:
// the area's ground map once per area, each render record the draw dispatches at its world matrix, and the records of
// the objects the view cull left out (issue 0184).
#pragma once

#include "shadow_scene.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class Core;

namespace tomba::render {

class ShadowCasters {
public:
  // The area's ground map, all of it, as one world-space mesh: built after each area's setup.
  [[nodiscard]] std::shared_ptr<const psx::present::ShadowMesh> world(Core &core);
  // A new area is set up: its ground map and blocks are read again.
  void forgetArea();
  // Render record `record`'s geometry block (+0x40, Render_cmdListDispatch) cast from the current scene at the record's
  // world rotation (+0x18, s16 4.12, row r column c at +6r+2c) and position (+0x2C/30/34).
  void place(Core &core, std::uint32_t record);
  // `node` is drawn from its render records (Render::cmdListDispatch), so others of its kind are too.
  void drawnByRecords(Core &core, std::uint32_t node);
  // The records of `nodes` (Cull::outsideView) that stay undrawn this tick, of a kind known to be drawn from records.
  void
  addOutsideView(Core &core, std::span<const std::uint32_t> nodes, std::vector<psx::present::ShadowPlacement> &placed);

private:
  [[nodiscard]] std::optional<psx::present::ShadowPlacement> placement(Core &core, std::uint32_t record);
  struct Block {
    std::uint64_t geometry = 0;
    std::shared_ptr<const psx::present::ShadowMesh> mesh;
  };
  std::shared_ptr<const psx::present::ShadowMesh> world_;
  std::unordered_map<std::uint32_t, Block> blocks_;
  std::unordered_set<std::uint64_t> recordKinds_; // nodeKind of each node drawn from records in this area
};

} // namespace tomba::render

// game/render/shadow_casters.h — what casts the sun's shadows (plan 0073), as meshes the shadow map keeps on the GPU:
// the area's ground map once per area, and each render record the draw dispatches at its world matrix.
#pragma once

#include "shadow_scene.h"

#include <cstdint>
#include <memory>
#include <unordered_map>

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

private:
  struct Block {
    std::uint64_t geometry = 0;
    std::shared_ptr<const psx::present::ShadowMesh> mesh;
  };
  std::shared_ptr<const psx::present::ShadowMesh> world_;
  std::unordered_map<std::uint32_t, Block> blocks_;
};

} // namespace tomba::render

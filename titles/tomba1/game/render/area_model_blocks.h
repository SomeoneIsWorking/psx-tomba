// The area model's block list (0x8002DA2C): each area overlay's hook (table 0x8007C640) lists the 80-unit blocks of
// the room model around the camera that the 320-column picture shows. Under a widening each listed run of blocks
// grows on each side in proportion to that side's drawn margin, so the canvas margins show the room's own model.
#pragma once

#include "mesh_draw.h"

#include <cstdint>

class Core;

namespace tomba1 {

// The draw list drawAreaModelList 0x8004DB3C walks (count at +3, block pointers from +4) and the room model it lists
// from (block count at +0, block offsets from +4).
struct AreaModelList {
  static std::uint32_t block(Core &core, std::uint32_t model, std::uint32_t index);
  static bool listed(Core &core, std::uint32_t pointer);
  // False when the list is full.
  static bool append(Core &core, std::uint32_t pointer);
};

// False when the entry was refused.
bool installAreaModelBlocks(const InstallOverride &install);

} // namespace tomba1

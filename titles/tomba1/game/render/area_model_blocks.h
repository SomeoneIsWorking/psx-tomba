// The area model's block list (0x8002DA2C): each area overlay's hook (table 0x8007C640) lists the 80-unit blocks of
// the room model around the camera that the 320-column picture shows. Under a widening each listed run of blocks
// grows on each side in proportion to that side's drawn margin, so the canvas margins show the room's own model.
#pragma once

#include "mesh_draw.h"

namespace tomba1 {

// False when the entry was refused.
bool installAreaModelBlocks(const InstallOverride &install);

} // namespace tomba1

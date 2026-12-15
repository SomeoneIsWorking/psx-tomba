// The resident object culls 0x80022C08, 0x80022D3C and 0x80022E44: an object is listed for drawing, weapon hits and its
// update while its anchor is within a margin of the 320-column picture. Under a widening the window grows by the drawn
// margins, so an object anchored past the retail window whose sprite reaches the canvas is listed as at 4:3.
#pragma once

#include "mesh_draw.h"

namespace tomba1 {

// False when an entry was refused.
bool installObjectCull(const InstallOverride &install);

} // namespace tomba1

// The event title's letter tiles fly in from just past the picture's right edge. Under a widening they start past the
// drawn picture's edge instead of inside it.
#pragma once

#include "mesh_draw.h"

namespace tomba1 {

// False when the entry was refused.
bool installEventTitle(const InstallOverride &install);

} // namespace tomba1

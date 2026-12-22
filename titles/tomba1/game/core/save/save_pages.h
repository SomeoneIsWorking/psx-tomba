// DSPSUB2's save and load pages without the memory card (plan 0168): the port's card is taken, checks show nothing,
// questions with one answer are answered, and the words are about saves.
#pragma once

#include "mesh_draw.h"

#include <cstdint>

namespace tomba1 {

class SavePages {
public:
  // The DSPSUB2 leaves, bound at each landing of its image; true for any other image.
  static bool installOverlay(const InstallOverride &install, std::uint64_t contentIdentity);
};

} // namespace tomba1

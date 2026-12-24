// overlay_natives.h — the natives of the code module at 0x800E7388, bound when its read lands and again when a loaded
// state put another module there.
#pragma once

#include "mesh_draw.h"
#include "stock_libcd.h"

#include <cstdint>

class Core;

namespace tomba1 {

class OverlayNatives {
public:
  static void landed(Core &core, const psx::cd::StockReadLanding &landing);
  // After a state was loaded: its module is active under an identity of its own.
  static void adoptRestored(Core &core);
};

// Binds a native function at an address under the image that owns it now.
InstallOverride installerFor(Core &core);

} // namespace tomba1

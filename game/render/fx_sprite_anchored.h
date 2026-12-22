// game/render/fx_sprite_anchored.h — the single-anchor sprite emitters of type-0x20 render nodes, and A01's for
// objects.
// Each projects the node's anchor through the scene camera, publishes its point/depth/scales, and stamps its records.
#pragma once
#include "core.h"
#include "emit_memory.h"
#include "list_job.h"
#include <stdint.h>

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

class FxSpriteAnchored {
public:
  enum class Variant : uint8_t { Uniform, ByteScale, ScalePair, Cued, AnimatedQuads, ObjectQuads };
  static constexpr uint32_t kEmitters[6] = {
      0x80027CB4u, 0x80027E5Cu, 0x8002801Cu, 0x8002DBE4u, 0x800286CCu, 0x8012E868u};

  enum class Drawn : uint8_t { Nothing, Culled, Stamped };
  // The emitter's body over `memory`: `call.list` is the node, `call.ot` the active OT.
  static Drawn draw(const psx::present::EmitMemory &memory, Variant variant, const render::ListCall &call);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

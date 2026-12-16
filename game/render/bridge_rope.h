// game/render/bridge_rope.h — A00's rope-bridge ropes, FUN_80134064: the guest's flat strip, or under
// ModSettings::solidObjects a round rope lashed at the deck and tied round a stake at its cliff anchor (plan 0071).
#pragma once

#include <cstdint>

struct Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::render {

class BridgeRope {
public:
  // FUN_80134064(node = a0, length = a1), called by the bridge renderer FUN_801341E8 once per rope with the rope's
  // rotation and its deck end loaded in the GTE: the rope runs from the local origin along -y for `length`.
  static constexpr std::uint32_t kDraw = 0x80134064u;

  static void draw(Core *core);
  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::render

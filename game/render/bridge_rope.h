// game/render/bridge_rope.h — A00's rope-bridge ropes, FUN_80134064: the guest's flat strip, or under
// ModSettings::solidObjects a round rope from the deck over the bridge crank's own wheel, fixed to the cliff's lip
// (plans 0071 and 0080, issues 0142 and 0143).
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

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

  // The solid rope and pulley's own draw site, host-only (no guest function starts at an odd address): each
  // tests and writes depth.
  static constexpr std::uint32_t kSite = kDraw | 1u;

  void draw(Core *core);
  static void markDepth(Core &core);
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  // The edge of the cliff a rope is anchored on: the ground's height there (World Y points down) and its z.
  struct Lip {
    std::int32_t y = 0;
    std::int32_t z = 0;
  };
  struct Cliff {
    std::uint32_t map = 0;
    std::int32_t x = 0;
    std::int32_t anchorZ = 0;
    std::optional<Lip> lip;
  };
  // The lip near `anchorZ` in the plane `x`, looking `toward` (+1 or -1 in z) the deck; none where no ground is drawn.
  std::optional<Lip> lipAt(Core &core, std::int32_t x, std::int32_t anchorZ, int toward);

  std::vector<Cliff> cliffs_;
};

} // namespace tomba::render

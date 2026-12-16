// game/render/bridge_rope.h — A00's rope-bridge ropes, FUN_80134064: the guest's flat strip, or under
// ModSettings::solidObjects a round rope over a pulley on a post on the drawn ground behind its anchor, down to a
// hanging counterweight (plan 0071).
#pragma once

#include <array>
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

  // The solid rope, post and pulley's own draw site, host-only (no guest function starts at an odd address): each
  // tests and writes depth.
  static constexpr std::uint32_t kSite = kDraw | 1u;

  void draw(Core *core);
  static void markDepth(Core &core);
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  // A rope's pulley post: the nearest place behind its anchor, away from the deck, where ground is drawn flat all
  // round and under its counterweight.
  struct Stake {
    std::int32_t x = 0;
    std::int32_t z = 0;
    std::int32_t foot = 0; // World Y, pointing down
  };
  struct Tie {
    std::uint32_t map = 0;
    std::array<std::int32_t, 4> ends{}; // deck x, z and anchor x, z
    std::optional<Stake> stake;
  };
  // `dropBehind`: how far behind the post the rope falls to its counterweight of `weightRadius`.
  std::optional<Stake>
  stakeFor(Core &core, const std::array<std::int32_t, 4> &ends, double dropBehind, double weightRadius);

  std::vector<Tie> ties_;
};

} // namespace tomba::render

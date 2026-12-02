// game/render/rope_bridge_draw.h — A00's rope bridge renderer FUN_801341E8, objListWalk2's mode-0 area arm.
#pragma once
#include <cstdint>

struct Core;

namespace tomba {

class Render;

// Retail skips the bridge's mesh while Tomba stands in sector 1 left of x 10901, where the 4:3 view never frames it;
// here the object cull that queued the node decides, so a wide view shows it (issue 0090).
class RopeBridgeDraw {
public:
  static void draw(Core &core, Render &render, std::uint32_t node);
};

} // namespace tomba

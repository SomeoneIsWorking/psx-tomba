// game/render/area_depth.h — AreaDepth: the areas past A00 whose ground, scenery and objects test per-pixel depth
// (psxport docs/presentation.md, Depth). A00's sites are OverlayGroundGt3Gt4's and the billboards Render's.
#pragma once

struct Core;

namespace tomba::render {

class AreaDepth {
public:
  // A01, the mine: its railings, posts and enemies are sorted per polygon and per model slot, so without a depth a
  // railing's pieces jumped in front of and behind an enemy crossing them (issue 0195).
  static void mark(Core &core);
};

} // namespace tomba::render

// game/render/scenery_walk.h — the cells of the ground each area draws: the area copies of A00's FUN_801401B8, the
// per-area calls of FUN_8003D0BC, and SOP's FUN_80109FE0.
#pragma once

#include <cstdint>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::render {

// Each walker takes the scene's cell list (a0 = 0x800F2418), loads the scene camera (scratchpad 0x1F8000F8, GTE control
// 0-7) and draws every listed cell's GT3 records and then its GT4 records with a pair of record emitters. The areas
// differ in the pair, which some choose by story state, and in what they step before and after the cells; those are
// data here and the loop is one. It draws every cell the gather found (GroundFootprint::listed), however many, and the
// guest's list only where the port has not gathered it (a loaded state's first draw).
class SceneryWalk {
public:
  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::render

// game/render/lava_floor.h — A01's lava floor: FUN_801311FC, called by the scenery walker FUN_80132358.
#pragma once

struct Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::render {

class LavaFloor {
public:
  // 59 vertices around their homes (0x801388F4), each swayed by its own angle (0x80139014, walked by rand)
  // at y -2000, then 44 raw-textured GT4 cells (0x801389E0: four vertex indices and a corner-shade mask)
  // linked at the farthest bucket between two texture windows; the texture scrolls one row a call. The guest
  // keeps a cell with some corner X < 320; the cut is the draw window.
  static void draw(Core *c);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::render

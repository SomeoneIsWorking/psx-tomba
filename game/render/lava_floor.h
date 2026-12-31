// game/render/lava_floor.h — A01's lava floor: FUN_801311FC, called by the scenery walker FUN_80132358.
#pragma once

#include <cstdint>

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
  // keeps a cell with some corner X < 320; the cut is the draw window. Under ModSettings::betterLava the cells are
  // drawn by BetterLava instead, and guest memory keeps the guest's.
  static void draw(Core *c);

  static constexpr std::uint32_t kEntry = 0x801311FCu;
  static constexpr std::uint32_t kHomes = 0x801388F4u;  // per vertex {s16 x, s16 z}
  static constexpr std::uint32_t kAngles = 0x80139014u; // per vertex s16
  static constexpr std::uint32_t kCells = 0x801389E0u;  // per cell {u8 v0, v1, v2, v3, shade}
  static constexpr std::uint32_t kVertexCount = 0x3Bu;
  static constexpr std::uint32_t kCellCount = 0x2Cu;
  static constexpr std::uint32_t kCellBytes = 5u;
  static constexpr std::int32_t kFloorY = -2000;
  static constexpr std::int32_t kSwayStep = 0x10; // an angle's turn a draw, and up to 0x1F more
  static constexpr std::int32_t kLongestSwayStep = kSwayStep + 0x1F;
  static constexpr std::uint16_t kClutWord = 0x3073u;

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::render

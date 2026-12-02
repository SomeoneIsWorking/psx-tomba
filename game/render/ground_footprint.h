// game/render/ground_footprint.h — the ground grid cells each area draws: the view triangle its scene prepass hands to
// its grid gather, lengthened by the draw distance and opened to the draw window's width.
#pragma once

#include <cstdint>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::render {

class GroundFootprint {
public:
  // A triangle corner in grid cells (0x280 world units), as the prepasses store it: x, then z.
  struct Cell {
    std::int32_t x = 0;
    std::int32_t z = 0;
  };

  // A view triangle: the apex and its two far corners.
  struct Triangle {
    Cell apex;
    Cell left;
    Cell right;
    // Inside, edges included.
    [[nodiscard]] bool contains(Cell cell) const;
  };

  // Each area's prepass (the scene RUN table, 0x80015A98) casts its two far corners at the camera's yaw -/+ a
  // half-angle sized for the 4:3 frustum (0x800A3F94). A wide canvas widens the frustum's half-width at every depth
  // by (160 + margin) / 160, so the far corners move apart from their midpoint by that ratio; that triangle is
  // retail's reach. The draw distance then moves them away from the apex by its increase, as `Cull::farLimit` does
  // the object culls' far limits. Both round outward; within retail's reach the grid's visibility bits still pick the
  // cells. `table` is the gather's cell list (columns at +8, rows at +10); `a00` says it is A00's gather, whose cell
  // test is known.
  void open(Core *c, std::uint32_t table, bool a00, Cell apex, Cell &left, Cell &right);

  // Whether A00's last gather drew the ground cell under a world x, z; true where no A00 gather is known.
  [[nodiscard]] bool drawn(Core *c, std::int32_t worldX, std::int32_t worldZ) const;

  // A00's cell test (FUN_8013FAE0): a cell inside the gather's triangle is drawn where its visibility bits name the
  // current view group, and everywhere past retail's reach, where no view group was drawn for (issue 0089).
  [[nodiscard]] bool cellDrawn(Core *c, Cell cell) const;

  // Every area's grid gather (A00 FUN_8013F4DC and its copies; a0 table, a1 apex, a2/a3 far corners) opens its
  // triangle, then runs.
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  // The last gather's triangle, and the same before the draw distance: retail's reach, widened.
  Triangle reach_;
  Triangle retail_;
  bool a00Gathered_ = false;
  std::int32_t columns_ = 0;
  std::int32_t rows_ = 0;
};

} // namespace tomba::render

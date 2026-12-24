// game/render/ground_footprint.h — the ground grid cells each area draws: the view triangle its scene prepass hands to
// its grid gather, lengthened by the draw distance and opened to the draw window's width, and every cell in it. The
// port's list has no room limit; the guest's holds 0xFE (issues 0126, 0173, plan 0175).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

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

  // A point on the grid in cells.
  struct Point {
    double x = 0.0;
    double z = 0.0;
  };

  // A view triangle: the apex and its two far corners.
  struct Triangle {
    Point apex;
    Point left;
    Point right;
    // Inside, edges included.
    [[nodiscard]] bool contains(Point at) const;
    // Whether it overlaps `cell`'s square, edges included.
    [[nodiscard]] bool touches(Cell cell) const;
  };

  // Each area's prepass (the scene RUN table, 0x80015A98) casts its two far corners at the camera's yaw -/+ a
  // half-angle (0x800A3F94, about 40 degrees) wider than the 4:3 frame's atan(160 / H); A00's visibility bits fit the
  // ground to the frame. A wide canvas widens the frustum's half-width at every depth by (160 + margin) / 160, so the
  // far corners move apart from their midpoint by that ratio. The draw distance then moves them away from the apex by
  // its increase, as `Cull::farLimit` does the object culls' far limits. Both round outward. `table` is the gather's
  // cell list (columns at +8, rows at +10); `a00` says it is A00's gather, whose cell test is known.
  void open(Core *c, std::uint32_t table, bool a00, Cell apex, Cell &left, Cell &right);

  // The scene's cell list: its count byte, its ground map, and its slots, of which the guest has room for kListCapacity
  // (the word after them is another variable).
  static constexpr std::uint32_t kListCount = 6u;
  static constexpr std::uint32_t kListMap = 0xCu;
  static constexpr std::uint32_t kListSlots = 0x10u;
  static constexpr std::uint8_t kListCapacity = 0xFEu;

  // A cell the gather listed: its map slot, and whether A00's view group's visibility bits name it. A cell they leave
  // out is one the retail camera never sees from here, whose models then lack the faces turned this way.
  struct Listed {
    std::uint16_t slot = 0;
    bool framed = true;
  };

  // SOP's gather (FUN_8010A3AC) of the triangle its native prepass cast, opened here.
  void gatherSop(Core *c, std::uint32_t table, Cell apex, Cell left, Cell right);
  // Every slot the last gather listed into `list`, however many; empty when the list is not that gather's (a loaded
  // state's before its first).
  [[nodiscard]] std::span<const Listed> listed(Core *c, std::uint32_t list) const;

  // Whether A00's last gather drew the ground cell under a world x, z; true where no A00 gather is known.
  [[nodiscard]] bool drawn(Core *c, std::int32_t worldX, std::int32_t worldZ) const;

  // A00's cell test (FUN_8013FAE0): a cell of the opened triangle with a corner in the 4:3 frame's wedge is drawn
  // where its visibility bits name the current view group; the rest of the opened triangle (the wide margins, the draw
  // distance) no view group was drawn for, so it is drawn (issues 0089, 0098, 0103). With an increased draw distance
  // the bits decide nothing: from the hill they drop the town's cells while the objects on them still show (0144).
  [[nodiscard]] bool cellDrawn(Core *c, Cell cell) const;

  // Whether A00's visibility bits (FUN_8013FAE0) name the current view group for a cell of the grid.
  [[nodiscard]] static bool framed(Core *c, Cell cell);

  // Every area's grid gather (A00 FUN_8013F4DC and its copies; a0 table, a1 apex, a2/a3 far corners): the triangle
  // opened, then every cell in it listed.
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  struct Area;
  template <std::size_t I> static void gather(Core *c);
  template <std::size_t... I>
  static void declareGathers(native::NativeOverrideCatalog &natives, std::index_sequence<I...> areas);
  // Lists the cells of a triangle in `area`'s order and by its cell test: all of them here, and into `table` as many as
  // the guest's list holds.
  void list(Core *c, const Area &area, std::uint32_t table, Cell apex, Cell second, Cell third);

  // The last gather's opened triangle, and the 4:3 frame's wedge within the prepass's own.
  Triangle reach_;
  Triangle frame_;
  bool a00Gathered_ = false;
  bool everyCell_ = false;
  std::int32_t columns_ = 0;
  std::int32_t rows_ = 0;
  std::uint32_t list_ = 0;
  std::vector<Listed> slots_;
};

} // namespace tomba::render

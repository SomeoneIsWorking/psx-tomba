// game/render/ground_footprint.cpp — GroundFootprint, see ground_footprint.h.
#include "ground_footprint.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "engine_types.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "frame/frame_cut.h"
#include "gte_registers.h"
#include "wide_window.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <lucent/log.h>
#include <string_view>
#include <utility>
#include <vector>

namespace tomba::render {

namespace {

constexpr std::int32_t kCellSize = 0x280;

std::int32_t away(double from, double to) {
  return static_cast<std::int32_t>(to >= from ? std::ceil(to) : std::floor(to));
}

GroundFootprint::Cell readCell(Core *c, std::uint32_t at) {
  return {.x = static_cast<std::int32_t>(c->mem_r32(at)), .z = static_cast<std::int32_t>(c->mem_r32(at + 4u))};
}

GroundFootprint::Cell readNarrowCell(Core *c, std::uint32_t at) {
  return {.x = c->mem_r16s(at), .z = c->mem_r16s(at + 2u)};
}

GroundFootprint::Point point(GroundFootprint::Cell cell) {
  return {.x = static_cast<double>(cell.x), .z = static_cast<double>(cell.z)};
}

// The prepass's triangle narrowed to what the 4:3 frame shows: moved from its apex cell to the camera's own place,
// its far corners pulled to their midpoint by the frame's half-width tangent (160 / H) over the triangle's own.
GroundFootprint::Triangle
frameWedge(Core *c, GroundFootprint::Cell apex, GroundFootprint::Cell left, GroundFootprint::Cell right) {
  const GroundFootprint::Point eye{.x = static_cast<double>(c->mem_r16s(T2_CAM_POS_X)) / kCellSize,
                                   .z = static_cast<double>(c->mem_r16s(T2_CAM_POS_Z)) / kCellSize};
  const double midX = ((left.x + right.x) / 2.0) - apex.x;
  const double midZ = ((left.z + right.z) / 2.0) - apex.z;
  const double halfX = (left.x - right.x) / 2.0;
  const double halfZ = (left.z - right.z) / 2.0;
  const double projectionPlane = static_cast<double>(c->gte().readControl(psx::gte::kH) & 0xFFFFu);
  const double ratio =
      (wide_window::kGuestWidth / 2.0 / projectionPlane) / (std::hypot(halfX, halfZ) / std::hypot(midX, midZ));
  return {.apex = eye,
          .left = {.x = eye.x + midX + (halfX * ratio), .z = eye.z + midZ + (halfZ * ratio)},
          .right = {.x = eye.x + midX - (halfX * ratio), .z = eye.z + midZ - (halfZ * ratio)}};
}

// A00's grid visibility bytes (FUN_8013FAE0): view groups in bits 4-7, one row of 0x34 cells per z, tested
// against the current view group's bit.
constexpr std::uint32_t kA00CellBits = 0x8014C804u;
constexpr std::uint32_t kA00ViewGroup = 0x8014C800u;
constexpr std::uint32_t kA00CellTest = 0x8013FAE0u;
constexpr std::int32_t kVisibilityColumns = 0x34;

std::uint8_t visibilityByte(Core *c, std::uint32_t bitsPointer, GroundFootprint::Cell cell) {
  return c->mem_r8(c->mem_r32(bitsPointer) + static_cast<std::uint32_t>((cell.z * kVisibilityColumns) + cell.x));
}

// a0 column, a1 row; v0 nonzero for a drawn cell.
void a00CellTest(Core *c) {
  const GroundFootprint::Cell cell{.x = static_cast<std::int32_t>(c->r[4]), .z = static_cast<std::int32_t>(c->r[5])};
  c->r[2] = eng(c).groundFootprint.cellDrawn(c, cell) ? 1u : 0u;
}

// A01 FUN_8012F864: the group's bit as stored; no group draws every cell.
bool a01Drawn(Core *c, GroundFootprint::Cell cell) {
  const std::uint8_t group = c->mem_r8(0x80139000u);
  return group == 0u || (visibilityByte(c, 0x80138FFCu, cell) & group) != 0u;
}

// A06 FUN_8013E090: A00's test inside the bits' 0x34 by 0x34 cells, none past them.
bool a06Drawn(Core *c, GroundFootprint::Cell cell) {
  if (cell.x >= kVisibilityColumns || cell.z >= kVisibilityColumns) {
    return false;
  }
  return (visibilityByte(c, 0x8014CE6Cu, cell) & static_cast<std::uint32_t>(c->mem_r16(0x8014CE68u) << 4u)) != 0u;
}

// The columns a row lists, both included.
struct Columns {
  std::int32_t first;
  std::int32_t last;
};
constexpr std::uint32_t kStage = FrameCut::kAreaByte + 1u;

// A01's stage 0x15 lists nothing west of column 0x1B.
Columns a01Columns(Core *c, Columns row, std::int32_t /*columns*/) {
  return {.first = c->mem_r8(kStage) == 0x15u ? std::max(row.first, 0x1B) : row.first, .last = row.last};
}

// A0L lists the half of its map its stage plays in, the middle column in both (FUN_8010B4EC).
Columns a0lColumns(Core *c, Columns row, std::int32_t columns) {
  const std::int32_t middle = columns / 2;
  return c->mem_r8(kStage) == 1u ? Columns{.first = std::max(row.first, middle), .last = row.last}
                                 : Columns{.first = row.first, .last = std::min(row.last, middle)};
}

} // namespace

// What an area's gather does its own way.
struct GroundFootprint::Area {
  std::string_view image;
  std::uint32_t gather;
  // Whether it lists a cell; none for every cell the map has.
  bool (*drawn)(Core *c, Cell cell) = nullptr;
  // The part of a row it lists; none for the whole row.
  Columns (*columns)(Core *c, Columns row, std::int32_t columns) = nullptr;
  bool narrowCorners = false; // s16 x, z: the boss arenas' prepasses; the others store s32
};

namespace {

template <typename Area> constexpr auto areas() {
  const auto a00Drawn = [](Core *c, GroundFootprint::Cell cell) {
    return eng(c).groundFootprint.cellDrawn(c, cell);
  };
  // tomba2-decomp: the RUN table's entries; A09 has none.
  return std::array{
      Area{.image = "A00", .gather = 0x8013F4DCu, .drawn = a00Drawn},
      Area{.image = "A01", .gather = 0x8012F188u, .drawn = a01Drawn, .columns = a01Columns},
      Area{.image = "A02", .gather = 0x80124138u},
      Area{.image = "A03", .gather = 0x8010EC34u},
      Area{.image = "A04", .gather = 0x801170A8u},
      Area{.image = "A05", .gather = 0x80136788u},
      Area{.image = "A06", .gather = 0x8013DA8Cu, .drawn = a06Drawn},
      Area{.image = "A07", .gather = 0x8012E610u},
      Area{.image = "A08", .gather = 0x8012AEC0u},
      Area{.image = "A0A", .gather = 0x80110CF8u, .narrowCorners = true},
      Area{.image = "A0B", .gather = 0x80113A28u},
      Area{.image = "A0C", .gather = 0x8011478Cu},
      Area{.image = "A0D", .gather = 0x80114020u},
      Area{.image = "A0E", .gather = 0x80114D30u},
      Area{.image = "A0F", .gather = 0x80115FF4u},
      Area{.image = "A0G", .gather = 0x8010CCDCu, .narrowCorners = true},
      Area{.image = "A0H", .gather = 0x8010BFBCu, .narrowCorners = true},
      Area{.image = "A0I", .gather = 0x8010C440u, .narrowCorners = true},
      Area{.image = "A0J", .gather = 0x8010B420u, .narrowCorners = true},
      Area{.image = "A0K", .gather = 0x80116E68u},
      Area{.image = "A0L", .gather = 0x8010B61Cu, .columns = a0lColumns},
  };
}

} // namespace

// The guest's gathers are one body: the triangle's rows top to bottom, each from its left to its right edge in 16.16
// steps clamped to the grid, append every drawn cell's map slot.
void GroundFootprint::list(Core *c, const Area &area, std::uint32_t table, Cell apex, Cell second, Cell third) {
  slots_.clear();
  list_ = table;
  if (second.z == apex.z && second.z == third.z) {
    return;
  }
  // Sorted by row: top, middle, bottom (the guest's swaps, ties keeping the earlier corner on top).
  Cell top = apex;
  Cell mid = second;
  if (second.z < apex.z) {
    std::swap(top, mid);
  }
  Cell bottom = third;
  if (third.z < top.z) {
    std::swap(top, bottom);
  }
  if (bottom.z < mid.z) {
    std::swap(mid, bottom);
  }
  const auto fixed = [](std::int32_t whole) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(whole) << 16u);
  };
  const std::int32_t upper = mid.z - top.z;
  const std::int32_t span = bottom.z - top.z;
  std::int32_t right = 0;
  std::int32_t left = 0;
  std::int32_t topStep = 0;
  if (upper == 0) {
    right = fixed(std::max(top.x, mid.x));
    left = fixed(std::min(top.x, mid.x));
  } else {
    right = fixed(top.x);
    left = right;
    topStep = fixed(mid.x - top.x) / upper;
  }
  right += 0x10000;
  const std::int32_t lowerStep = mid.z == bottom.z ? 0 : fixed(bottom.x - mid.x) / (bottom.z - mid.z);
  const std::int32_t longStep = fixed(bottom.x - top.x) / span;
  // The middle corner on the long edge's left: the short edges bound each row's right end.
  const bool shortRight = (-span * (mid.x - top.x)) + ((bottom.x - top.x) * upper) < 1;
  const std::int32_t rows = c->mem_r16s(table + 10u);
  const std::int32_t columns = c->mem_r16s(table + 8u);
  const std::uint32_t slots = c->mem_r32(table + kListMap) + 4u;
  const auto row = [&](std::int32_t z) {
    if (z < 0 || z >= rows) {
      return;
    }
    Columns part{.first = std::max(left >> 16, 0), .last = std::min(right >> 16, columns - 1)};
    if (area.columns != nullptr) {
      part = area.columns(c, part, columns);
    }
    for (std::int32_t x = part.first; x <= part.last; ++x) {
      const std::int16_t slot = c->mem_r16s(slots + (static_cast<std::uint32_t>((x * rows) + z) * 2u));
      const Cell cell{.x = x, .z = z};
      if (slot == -1 || (area.drawn != nullptr && !area.drawn(c, cell))) {
        continue;
      }
      slots_.push_back({.slot = static_cast<std::uint16_t>(slot), .framed = !a00Gathered_ || framed(c, cell)});
    }
  };
  std::int32_t z = top.z;
  for (; z < mid.z; ++z) {
    row(z);
    (shortRight ? right : left) += topStep;
    (shortRight ? left : right) += longStep;
  }
  for (; z <= bottom.z; ++z) {
    row(z);
    (shortRight ? right : left) += lowerStep;
    (shortRight ? left : right) += longStep;
  }
  const auto count = static_cast<std::uint8_t>(std::min<std::size_t>(slots_.size(), kListCapacity));
  for (std::uint32_t n = 0; n < count; ++n) {
    c->mem_w16(table + kListSlots + (n * 2u), slots_[n].slot);
  }
  c->mem_w8(table + kListCount, count);
  lucent::debug("groundlist", "{} lists {} cells of a {}x{} map", area.image, slots_.size(), columns, rows);
}

void GroundFootprint::gatherSop(Core *c, std::uint32_t table, Cell apex, Cell left, Cell right) {
  constexpr Area kSop{.image = "SOP", .gather = 0x8010A3ACu};
  open(c, table, false, apex, left, right);
  list(c, kSop, table, apex, left, right);
}

template <std::size_t I> void GroundFootprint::gather(Core *c) {
  static constexpr Area kArea = areas<Area>().at(I);
  constexpr auto corner = kArea.narrowCorners ? readNarrowCell : readCell;
  const std::uint32_t table = c->r[4];
  const Cell apex = corner(c, c->r[5]);
  Cell left = corner(c, c->r[6]);
  Cell right = corner(c, c->r[7]);
  GroundFootprint &footprint = eng(c).groundFootprint;
  footprint.open(c, table, I == 0, apex, left, right);
  footprint.list(c, kArea, table, apex, left, right);
}

template <std::size_t... I>
void GroundFootprint::declareGathers(native::NativeOverrideCatalog &natives, std::index_sequence<I...> /*areas*/) {
  (natives.declareOverlay(areas<Area>().at(I).image, areas<Area>().at(I).gather, "GroundFootprint::gather", &gather<I>),
   ...);
}

void GroundFootprint::open(Core *c, std::uint32_t table, bool a00, Cell apex, Cell &left, Cell &right) {
  const auto stretch = [](Cell &cell, double fromX, double fromZ, double ratio) {
    cell = {.x = away(cell.x, fromX + ((cell.x - fromX) * ratio)),
            .z = away(cell.z, fromZ + ((cell.z - fromZ) * ratio))};
  };
  frame_ = frameWedge(c, apex, left, right);
  const int margin = wide_window::marginColumns(c);
  if (margin != 0) {
    const double half = wide_window::kGuestWidth / 2.0;
    const double ratio = (half + margin) / half;
    const double midX = (left.x + right.x) / 2.0;
    const double midZ = (left.z + right.z) / 2.0;
    stretch(left, midX, midZ, ratio);
    stretch(right, midX, midZ, ratio);
  }
  const psx::game::DrawDistance reach = ModSettings::drawDistance();
  everyCell_ = reach.increased();
  if (reach.increased()) {
    const double ratio = 1.0 + (static_cast<double>(reach.percent()) / 100.0);
    stretch(left, apex.x, apex.z, ratio);
    stretch(right, apex.x, apex.z, ratio);
  }
  a00Gathered_ = a00;
  columns_ = c->mem_r16s(table + 8u);
  rows_ = c->mem_r16s(table + 10u);
  reach_ = {.apex = point(apex), .left = point(left), .right = point(right)};
}

std::span<const GroundFootprint::Listed> GroundFootprint::listed(Core *c, std::uint32_t list) const {
  const std::size_t count = c->mem_r8(list + kListCount);
  bool held = list == list_ && count == std::min<std::size_t>(slots_.size(), kListCapacity);
  for (std::uint32_t n = 0; held && n < count; ++n) {
    held = c->mem_r16(list + kListSlots + (n * 2u)) == slots_[n].slot;
  }
  return held ? std::span<const Listed>(slots_) : std::span<const Listed>();
}

bool GroundFootprint::drawn(Core *c, std::int32_t worldX, std::int32_t worldZ) const {
  if (!a00Gathered_ || c->mem_r8(FrameCut::kAreaByte) != 0) {
    return true;
  }
  const Cell cell{.x = worldX / kCellSize, .z = worldZ / kCellSize};
  if (cell.x < 0 || cell.z < 0 || cell.x >= columns_ || cell.z >= rows_) {
    return false;
  }
  return cellDrawn(c, cell);
}

bool GroundFootprint::cellDrawn(Core *c, Cell cell) const {
  if (!reach_.touches(cell)) {
    return false;
  }
  if (everyCell_) {
    return true;
  }
  const Point corner = point(cell);
  if (!frame_.contains(corner) && !frame_.contains({.x = corner.x + 1.0, .z = corner.z}) &&
      !frame_.contains({.x = corner.x, .z = corner.z + 1.0}) &&
      !frame_.contains({.x = corner.x + 1.0, .z = corner.z + 1.0})) {
    return true;
  }
  return framed(c, cell);
}

bool GroundFootprint::framed(Core *c, Cell cell) {
  const std::uint8_t bits = visibilityByte(c, kA00CellBits, cell);
  return (bits & static_cast<std::uint32_t>(c->mem_r8(kA00ViewGroup) << 4u)) != 0u;
}

bool GroundFootprint::Triangle::contains(Point at) const {
  const auto side = [&](Point from, Point to) {
    return ((to.x - from.x) * (at.z - from.z)) - ((to.z - from.z) * (at.x - from.x));
  };
  const double first = side(apex, left);
  const double far = side(left, right);
  const double last = side(right, apex);
  return (first >= 0 && far >= 0 && last >= 0) || (first <= 0 && far <= 0 && last <= 0);
}

bool GroundFootprint::Triangle::touches(Cell cell) const {
  const std::array<Point, 3> corners{apex, left, right};
  const std::array<Point, 4> square{{{.x = static_cast<double>(cell.x), .z = static_cast<double>(cell.z)},
                                     {.x = cell.x + 1.0, .z = static_cast<double>(cell.z)},
                                     {.x = static_cast<double>(cell.x), .z = cell.z + 1.0},
                                     {.x = cell.x + 1.0, .z = cell.z + 1.0}}};
  // Separated when one of the two shapes' edge normals puts them on opposite sides.
  const auto apart = [&](double axisX, double axisZ) {
    double low = std::numeric_limits<double>::infinity();
    double high = -std::numeric_limits<double>::infinity();
    for (const Point &p : corners) {
      low = std::min(low, (p.x * axisX) + (p.z * axisZ));
      high = std::max(high, (p.x * axisX) + (p.z * axisZ));
    }
    double squareLow = std::numeric_limits<double>::infinity();
    double squareHigh = -std::numeric_limits<double>::infinity();
    for (const Point &p : square) {
      squareLow = std::min(squareLow, (p.x * axisX) + (p.z * axisZ));
      squareHigh = std::max(squareHigh, (p.x * axisX) + (p.z * axisZ));
    }
    return high < squareLow || squareHigh < low;
  };
  if (apart(1.0, 0.0) || apart(0.0, 1.0)) {
    return false;
  }
  for (std::size_t edge = 0; edge != corners.size(); ++edge) {
    const Point &from = corners.at(edge);
    const Point &to = corners.at((edge + 1) % corners.size());
    if (apart(-(to.z - from.z), to.x - from.x)) {
      return false;
    }
  }
  return true;
}

void GroundFootprint::registerOverrides(native::NativeOverrideCatalog &natives) {
  declareGathers(natives, std::make_index_sequence<areas<Area>().size()>{});
  natives.declareOverlay(areas<Area>().front().image, kA00CellTest, "GroundFootprint::cellDrawn", &a00CellTest);
}

} // namespace tomba::render

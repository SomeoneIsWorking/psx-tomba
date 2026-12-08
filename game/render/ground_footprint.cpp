// game/render/ground_footprint.cpp — GroundFootprint, see ground_footprint.h.
#include "ground_footprint.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "engine_types.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "frame/frame_cut.h"
#include "gte_registers.h"
#include "native_dispatch.h"
#include "wide_window.h"
#include "world/ground_map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

namespace tomba::render {

namespace {

struct Gather {
  std::string_view image;
  std::uint32_t address;
};

// The gather each area's prepass calls (tomba2-decomp: the RUN table's entries, A09 has none).
constexpr std::array<Gather, 21> kGathers{{
    {"A00", 0x8013F4DCu}, {"A01", 0x8012F188u}, {"A02", 0x80124138u}, {"A03", 0x8010EC34u}, {"A04", 0x801170A8u},
    {"A05", 0x80136788u}, {"A06", 0x8013DA8Cu}, {"A07", 0x8012E610u}, {"A08", 0x8012AEC0u}, {"A0A", 0x80110CF8u},
    {"A0B", 0x80113A28u}, {"A0C", 0x8011478Cu}, {"A0D", 0x80114020u}, {"A0E", 0x80114D30u}, {"A0F", 0x80115FF4u},
    {"A0G", 0x8010CCDCu}, {"A0H", 0x8010BFBCu}, {"A0I", 0x8010C440u}, {"A0J", 0x8010B420u}, {"A0K", 0x80116E68u},
    {"A0L", 0x8010B61Cu},
}};

constexpr std::int32_t kCellSize = 0x280;

std::int32_t away(double from, double to) {
  return static_cast<std::int32_t>(to >= from ? std::ceil(to) : std::floor(to));
}

GroundFootprint::Cell readCell(Core *c, std::uint32_t at) {
  return {.x = static_cast<std::int32_t>(c->mem_r32(at)), .z = static_cast<std::int32_t>(c->mem_r32(at + 4u))};
}

void writeCell(Core *c, std::uint32_t at, GroundFootprint::Cell cell) {
  c->mem_w32(at, static_cast<std::uint32_t>(cell.x));
  c->mem_w32(at + 4u, static_cast<std::uint32_t>(cell.z));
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

// The most cell slots a gather's list holds (its count byte at +6, the slots at +0x10).
constexpr std::uint8_t kListSlots = 0xFEu;

// A00's gather (FUN_8013F4DC) after the triangle opened: the triangle's rows top to bottom, each from its left to its
// right edge in 16.16 steps clamped to the grid, list every drawn cell's map slot (up to 0xFE) at table +0x10, the
// count at +6. The guest stops at the full list, which its 4:3 triangle never reaches; the opened one passes it, and
// the rows it would lose are the last, nearest the eye. So when the cells outnumber the room, the farthest from the eye
// are left out and the rest listed in the guest's order.
void a00Gather(Core *c,
               std::uint32_t table,
               GroundFootprint::Cell apex,
               GroundFootprint::Cell second,
               GroundFootprint::Cell third) {
  if (second.z == apex.z && second.z == third.z) {
    return;
  }
  // Sorted by row: top, middle, bottom (the guest's swaps, ties keeping the earlier corner on top).
  GroundFootprint::Cell top = apex;
  GroundFootprint::Cell mid = second;
  if (second.z < apex.z) {
    std::swap(top, mid);
  }
  GroundFootprint::Cell bottom = third;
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
  struct Listed {
    std::int16_t slot;
    double distance; // from the eye, in cells
  };
  std::vector<Listed> cells;
  const GroundFootprint::Point eye = eng(c).groundFootprint.eye();
  const auto row = [&](std::int32_t z) {
    const std::int32_t rows = c->mem_r16s(table + 10u);
    if (z < 0 || z >= rows) {
      return;
    }
    const std::int32_t columns = c->mem_r16s(table + 8u);
    const std::int32_t last = std::min(right >> 16, columns - 1);
    const std::int32_t first = std::max(left >> 16, 0);
    const std::uint32_t slots = c->mem_r32(GroundMap::kPointer) + 4u;
    for (std::int32_t x = first; x <= last; ++x) {
      const std::int16_t slot = c->mem_r16s(slots + (static_cast<std::uint32_t>((x * rows) + z) * 2u));
      if (slot == -1 || !eng(c).groundFootprint.cellDrawn(c, {.x = x, .z = z})) {
        continue;
      }
      cells.push_back({.slot = slot, .distance = std::hypot(x + 0.5 - eye.x, z + 0.5 - eye.z)});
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
  const std::uint8_t count = c->mem_r8(table + 6u);
  const std::size_t room = count < kListSlots ? kListSlots - count : 0u;
  double farthest = std::numeric_limits<double>::infinity();
  if (cells.size() > room) {
    std::vector<double> distances(cells.size());
    std::ranges::transform(cells, distances.begin(), &Listed::distance);
    std::ranges::nth_element(distances, distances.begin() + static_cast<std::ptrdiff_t>(room));
    farthest = distances[room];
  }
  // Cells as far as the first left out are listed while room remains, in order.
  std::uint8_t listed = count;
  for (const Listed &cell : cells) {
    if (listed >= kListSlots || cell.distance > farthest) {
      continue;
    }
    c->mem_w16(table + 0x10u + (listed * 2u), static_cast<std::uint16_t>(cell.slot));
    ++listed;
  }
  c->mem_w8(table + 6u, listed);
}

template <std::size_t I> void gather(Core *c) {
  GroundFootprint::Cell left = readCell(c, c->r[6]);
  GroundFootprint::Cell right = readCell(c, c->r[7]);
  const GroundFootprint::Cell apex = readCell(c, c->r[5]);
  eng(c).groundFootprint.open(c, c->r[4], I == 0, apex, left, right);
  writeCell(c, c->r[6], left);
  writeCell(c, c->r[7], right);
  if constexpr (I == 0) {
    a00Gather(c, c->r[4], apex, left, right);
  } else {
    psx::cpu::callOriginalToReturn(*c, kGathers[I].address, psx::cpu::ExecutionBudget::currentTurn(*c), __func__);
  }
}

// A00's grid visibility bytes (FUN_8013FAE0): view groups in bits 4-7, one row of 0x34 cells per z, tested
// against the current view group's bit.
constexpr std::uint32_t kA00CellBits = 0x8014C804u;
constexpr std::uint32_t kA00RowCells = 0x34u;
constexpr std::uint32_t kA00ViewGroup = 0x8014C800u;
static_assert(std::string_view("A00") == kGathers[0].image);
constexpr std::uint32_t kA00CellTest = 0x8013FAE0u;

// a0 column, a1 row; v0 nonzero for a drawn cell.
void a00CellTest(Core *c) {
  const GroundFootprint::Cell cell{.x = static_cast<std::int32_t>(c->r[4]), .z = static_cast<std::int32_t>(c->r[5])};
  c->r[2] = eng(c).groundFootprint.cellDrawn(c, cell) ? 1u : 0u;
}

template <std::size_t... I>
void declareGathers(native::NativeOverrideCatalog &natives, std::index_sequence<I...> /*unused*/) {
  (natives.declareOverlay(kGathers[I].image, kGathers[I].address, "GroundFootprint::gather", &gather<I>), ...);
}

} // namespace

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
  if (reach.increased()) {
    const double ratio = static_cast<double>(100 + reach.percent()) / 100.0;
    stretch(left, apex.x, apex.z, ratio);
    stretch(right, apex.x, apex.z, ratio);
  }
  a00Gathered_ = a00;
  columns_ = c->mem_r16s(table + 8u);
  rows_ = c->mem_r16s(table + 10u);
  reach_ = {.apex = point(apex), .left = point(left), .right = point(right)};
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
  const Point corner = point(cell);
  if (!frame_.contains(corner) && !frame_.contains({.x = corner.x + 1.0, .z = corner.z}) &&
      !frame_.contains({.x = corner.x, .z = corner.z + 1.0}) &&
      !frame_.contains({.x = corner.x + 1.0, .z = corner.z + 1.0})) {
    return true;
  }
  const std::uint8_t bits = c->mem_r8(c->mem_r32(kA00CellBits) + (static_cast<std::uint32_t>(cell.z) * kA00RowCells) +
                                      static_cast<std::uint32_t>(cell.x));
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
  declareGathers(natives, std::make_index_sequence<kGathers.size()>{});
  natives.declareOverlay(kGathers[0].image, kA00CellTest, "GroundFootprint::cellDrawn", &a00CellTest);
}

} // namespace tomba::render

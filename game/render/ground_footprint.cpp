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

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string_view>
#include <utility>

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

template <std::size_t I> void gather(Core *c) {
  GroundFootprint::Cell left = readCell(c, c->r[6]);
  GroundFootprint::Cell right = readCell(c, c->r[7]);
  eng(c).groundFootprint.open(c, c->r[4], I == 0, readCell(c, c->r[5]), left, right);
  writeCell(c, c->r[6], left);
  writeCell(c, c->r[7], right);
  psx::cpu::callOriginalToReturn(*c, kGathers[I].address, psx::cpu::ExecutionBudget::currentTurn(*c), __func__);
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

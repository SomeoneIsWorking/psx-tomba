// game/render/clipped_ground.cpp — ClippedGround. See clipped_ground.h.
#include "clipped_ground.h"

#include "camera/camera_state.h"
#include "camera_lattice.h"
#include "clipped_water.h"
#include "core.h"
#include "entry/session.h"
#include "game.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "overlay_ground_gt3gt4.h"
#include "wide_window.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace tomba::render {
namespace {

constexpr std::uint32_t kQuadBit = 0x08u; // GP0 polygon code: four corners
constexpr std::uint32_t kBlendBit = 0x02u;
constexpr double kOtzPerDepth = 0.25;
constexpr double kSeam = 0.25; // native pixels

// `part` grown by kSeam round its middle on screen. A cut edge has corners its whole neighbour lacks, and at a sharp
// scale their rounding leaves a hairline between the two.
void closeSeams(const ViewClip::Projection &projection, ClipPolygon &part) {
  double midX = 0.0;
  double midY = 0.0;
  for (const ClipPoint &point : part.points()) {
    const ViewClip::Screen at = ViewClip::screen(projection, point);
    midX += at.x / static_cast<double>(part.size());
    midY += at.y / static_cast<double>(part.size());
  }
  for (ClipPoint &point : part.points()) {
    const ViewClip::Screen at = ViewClip::screen(projection, point);
    const double perPixel = point.viewZ / projection.h;
    point.viewX += std::copysign(kSeam, at.x - midX) * perPixel;
    point.viewY += std::copysign(kSeam, at.y - midY) * perPixel;
  }
}

using ViewPoint = std::array<double, 3>;

ViewPoint cross(const ViewPoint &a, const ViewPoint &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

double dot(const ViewPoint &a, const ViewPoint &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

ViewPoint viewPoint(const ClipPoint &point) {
  return {point.viewX, point.viewY, point.viewZ};
}

// Points about Tomba's body in view space, under the scene camera.
constexpr std::array<std::array<int, 2>, 9> kBody{
    {{-120, -20}, {0, -20}, {120, -20}, {-120, -100}, {0, -100}, {120, -100}, {-120, -180}, {0, -180}, {120, -180}}};
std::array<ViewPoint, kBody.size()> playerPoints(const psx::present::EmitMemory &memory) {
  constexpr std::uint32_t kWholePart = 2u; // of a 16.16 word
  const auto whole = [&](std::uint32_t address) {
    return static_cast<double>(memory.mem_r16s(address + kWholePart));
  };
  const ViewPoint at{whole(camera::kMasterX), whole(camera::kMasterY), whole(camera::kMasterZ)};
  std::array<ViewPoint, 3> row{};
  ViewPoint middle{};
  for (std::uint32_t i = 0; i < 3; ++i) {
    for (std::uint32_t n = 0; n < 3; ++n) {
      row.at(i).at(n) = memory.mem_r16s(CameraLattice::kCameraMatrix + (((i * 3u) + n) * 2u)) / 4096.0;
    }
    constexpr std::uint32_t kTranslation = 0x14u;
    middle.at(i) = dot(row.at(i), at) +
                   static_cast<std::int32_t>(memory.mem_r32(CameraLattice::kCameraMatrix + kTranslation + (i * 4u)));
  }
  std::array<ViewPoint, kBody.size()> points{};
  for (std::size_t n = 0; n < kBody.size(); ++n) {
    const auto [side, up] = kBody.at(n); // along the view's own x, and the world's y
    points.at(n) = {middle[0] + side + (row[0][1] * up), middle[1] + (row[1][1] * up), middle[2] + (row[2][1] * up)};
  }
  return points;
}

// Whether the convex `part` crosses the line from the eye to `point`, well before it.
bool hides(const ClipPolygon &part, const ViewPoint &point) {
  constexpr double kBefore = 0.75;
  if (point[2] <= 0.0) {
    return false;
  }
  bool above = false;
  bool below = false;
  for (std::size_t n = 0; n < part.size(); ++n) {
    const double side = dot(point, cross(viewPoint(part[n]), viewPoint(part[(n + 1) % part.size()])));
    above = above || side > 0.0;
    below = below || side < 0.0;
  }
  if (above == below) {
    return false;
  }
  const ViewPoint a = viewPoint(part[0]);
  const ViewPoint b = viewPoint(part[1]);
  const ViewPoint c = viewPoint(part[2]);
  const ViewPoint normal = cross({b[0] - a[0], b[1] - a[1], b[2] - a[2]}, {c[0] - a[0], c[1] - a[1], c[2] - a[2]});
  const double along = dot(normal, point);
  return along != 0.0 && dot(normal, a) / along < kBefore;
}

} // namespace

ClippedGround &ClippedGround::of(const psx::present::EmitMemory &memory) {
  return tomba::sessionOf(&memory.core()).clippedGround;
}

bool ClippedGround::coversPlayer(const psx::present::EmitMemory &memory,
                                 const ListCall &call,
                                 std::uint32_t record,
                                 bool quad) {
  psx::cpu::Gte &gte = memory.core().gte();
  const Pass pass{.list = call.list,
                  .translation = {gte.readControl(psx::gte::kTranslationX),
                                  gte.readControl(psx::gte::kTranslationY),
                                  gte.readControl(psx::gte::kTranslationZ)}};
  const bool judged = pass == pass_ && record > lastRecord_;
  lastRecord_ = record;
  if (judged) {
    return covers_;
  }
  pass_ = pass;
  covers_ = false;
  const auto body = playerPoints(memory);
  const std::uint32_t bytes = quad ? OverlayGroundGt3Gt4::kGt4Bytes : OverlayGroundGt3Gt4::kGt3Bytes;
  for (std::uint32_t n = 0; n < call.count && !covers_; ++n) {
    const ClippedWater::Placed placed = ClippedWater::place(memory, call.list + (n * bytes), quad);
    const auto beside = [&](const ClipPoint &corner) {
      return corner.viewZ <= placed.projection.h * ViewClip::kGteNearest;
    };
    if (std::ranges::none_of(placed.polygon.points(), beside)) {
      continue; // drawn whole by the emitter
    }
    const ClipPolygon part = ClippedWater::shown(memory.core(), placed, ViewClip::kHostNearest);
    covers_ = !part.empty() && std::ranges::any_of(body, [&](const ViewPoint &point) {
      return hides(part, point);
    });
  }
  return covers_;
}

void ClippedGround::Piece::toFar(Core &core, ClipPoint &corner, std::int32_t intensity) {
  constexpr double kWhole = 4096.0;
  constexpr double kFarUnit = 16.0; // the far colour's units in one of a colour byte
  const auto cued = [&](double colour, std::uint32_t reg) {
    const double far = static_cast<std::int32_t>(core.gte().readControl(reg)) / kFarUnit;
    return std::clamp(colour + ((far - colour) * intensity / kWhole), 0.0, 255.0);
  };
  corner.r = cued(corner.r, psx::gte::kFarRed);
  corner.g = cued(corner.g, psx::gte::kFarGreen);
  corner.b = cued(corner.b, psx::gte::kFarBlue);
}

std::int32_t ClippedGround::Piece::depth(const ClipPoint &corner) {
  return static_cast<std::int32_t>(std::lround(std::clamp(corner.viewZ, 0.0, 65535.0)));
}

void ClippedGround::Piece::scroll(std::uint32_t u, std::uint32_t v) {
  const auto moved = [](double texel, std::uint32_t by) {
    return static_cast<double>((static_cast<std::uint32_t>(texel) + by) & 0xFFu);
  };
  for (ClipPoint &corner : placed.polygon.points()) {
    corner.u = moved(corner.u, u);
    corner.v = moved(corner.v, v);
  }
}

void ClippedGround::Piece::shift(ClipPoint &corner, std::int32_t x, std::int32_t y) const {
  const double perPixel = std::max(corner.viewZ, 0.0) / placed.projection.h;
  corner.viewX += x * perPixel;
  corner.viewY += y * perPixel;
}

bool ClippedGround::widened(Core &core) {
  const psx::present::CullWindow window = tomba::wide_window::drawWindow(&core);
  return window.left < 0 || window.right > tomba::wide_window::kGuestWidth;
}

bool ClippedGround::dropped(const psx::present::EmitMemory &memory) {
  Core &core = memory.core();
  return !memory.hosted() && !sessionOf(&core).clippedGround.paused_ &&
         static_cast<std::int32_t>(core.gte().readControl(psx::gte::kFlag)) < 0;
}

ClippedGround::Piece ClippedGround::pieceOf(const psx::present::EmitMemory &memory, std::uint32_t record, bool quad) {
  return {.placed = ClippedWater::place(memory, record, quad),
          .flags = memory.mem_r32(record + 4u) >> 24u,
          .bias = 0,
          .bucket = std::nullopt};
}

void ClippedGround::link(const psx::present::EmitMemory &memory,
                         const ListCall &call,
                         std::uint32_t record,
                         const Piece &piece) {
  Core &core = memory.core();
  ClipPolygon part = ClippedWater::shown(core, piece.placed, ViewClip::kHostNearest);
  if (part.empty()) {
    return;
  }
  // Sorted by its farthest point: the hole it fills never hid anything, so it covers only what lies past all of it.
  double farthest = 0.0;
  for (const ClipPoint &point : part.points()) {
    farthest = std::max(farthest, point.viewZ);
  }
  const auto depth = static_cast<std::int32_t>(std::lround(farthest * kOtzPerDepth)) + piece.bias;
  std::int32_t bucket = piece.bucket ? static_cast<std::int32_t>(*piece.bucket) : OrderingTable::bucketOf(depth);
  if (bucket == OrderingTable::kNoBucket) {
    if (OrderingTable::compressDepth(depth) >= OrderingTable::kNearestBucket) {
      return;
    }
    bucket = OrderingTable::kNearestBucket;
  }
  const ClippedWater::Texture texture{.clut = memory.mem_r16(record + OverlayGroundGt3Gt4::kClutAt),
                                      .texPage = memory.mem_r16(record + OverlayGroundGt3Gt4::kPageAt)};
  const std::uint32_t code = (memory.mem_r32(record) >> 24u) & ~kQuadBit;
  if ((code & kBlendBit) == 0u) { // blended pieces would show the overlap
    closeSeams(piece.placed.projection, part);
  }
  const OrderingTable table(memory, call.ot);
  for (std::size_t n = 1; n + 1 < part.size(); ++n) {
    const auto packet =
        ClippedWater::triangle(piece.placed.projection, {&part[0], &part[n], &part[n + 1]}, texture, code);
    core.hostPackets.insertAfter(core,
                                 table.root(),
                                 table.hostSlot(static_cast<std::uint32_t>(bucket)),
                                 packet.view(),
                                 core.active_native_address);
  }
}

} // namespace tomba::render

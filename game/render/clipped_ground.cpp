// game/render/clipped_ground.cpp — ClippedGround. See clipped_ground.h.
#include "clipped_ground.h"

#include "clipped_water.h"
#include "core.h"
#include "entry/session.h"
#include "game.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "overlay_ground_gt3gt4.h"
#include "wide_window.h"

#include <algorithm>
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

// The flag bits that let an emitter hide a record (FogModelEmitter's phase and visit bits, ModelPacket's kHideFlag).
constexpr std::uint32_t kMayHide = 0x68u;

} // namespace

void ClippedGround::drawDropped(const psx::present::EmitMemory &memory,
                                const ListCall &call,
                                std::uint32_t record,
                                bool quad) {
  Core &core = memory.core();
  if (memory.hosted() || !sessionOf(&core).clippedGround.walking_ ||
      static_cast<std::int32_t>(core.gte().readControl(psx::gte::kFlag)) >= 0 ||
      ((memory.mem_r32(record + 4u) >> 24u) & kMayHide) != 0u) {
    return;
  }
  drawErrored(memory, call, record, quad);
}

void ClippedGround::drawErrored(const psx::present::EmitMemory &memory,
                                const ListCall &call,
                                std::uint32_t record,
                                bool quad) {
  Core &core = memory.core();
  const psx::present::CullWindow window = tomba::wide_window::drawWindow(&core);
  if (window.left >= 0 && window.right <= tomba::wide_window::kGuestWidth) {
    return;
  }
  const ClippedWater::Placed placed = ClippedWater::place(memory, record, quad);
  ClipPolygon part = ClippedWater::shown(core, placed);
  if (part.empty()) {
    return;
  }
  // Sorted by its farthest point: the hole it fills never hid anything, so it covers only what lies past all of it.
  double farthest = 0.0;
  for (const ClipPoint &point : part.points()) {
    farthest = std::max(farthest, point.viewZ);
  }
  const auto depth = static_cast<std::int32_t>(std::lround(farthest * kOtzPerDepth));
  std::int32_t bucket = OrderingTable::bucketOf(depth);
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
    closeSeams(placed.projection, part);
  }
  const OrderingTable table(memory, call.ot);
  for (std::size_t n = 1; n + 1 < part.size(); ++n) {
    const auto packet = ClippedWater::triangle(placed.projection, {&part[0], &part[n], &part[n + 1]}, texture, code);
    core.hostPackets.insertAfter(core,
                                 table.slot(OrderingTable::kFarthestBucket),
                                 table.slot(static_cast<std::uint32_t>(bucket)),
                                 packet.view(),
                                 OverlayGroundGt3Gt4::kEntityLoop);
  }
}

} // namespace tomba::render

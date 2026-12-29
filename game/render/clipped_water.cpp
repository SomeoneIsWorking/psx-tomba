// game/render/clipped_water.cpp — ClippedWater. See clipped_water.h.
#include "clipped_water.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "overlay_ground_gt3gt4.h"
#include "water_surface.h"
#include "wide_window.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace tomba::render {
namespace {

constexpr ClippedWater::Texture kShoreSurface{.clut = 0x3AFF, .texPage = 0x002F};
constexpr ClippedWater::Texture kShoreSeabed{.clut = 0x3A7F, .texPage = 0x000E};
constexpr std::uint32_t kBlendedGt3 = 0x36u;

std::uint32_t byte(double value) {
  return static_cast<std::uint32_t>(std::clamp(std::lround(value), 0L, 255L));
}

// Twice the signed area on screen, positive for the winding the ground's backface gate keeps.
double area(const ViewClip::Projection &projection, const ClipPolygon &polygon) {
  double sum = 0.0;
  for (std::size_t n = 0; n < polygon.size(); ++n) {
    const ViewClip::Screen a = ViewClip::screen(projection, polygon[n]);
    const ViewClip::Screen b = ViewClip::screen(projection, polygon[(n + 1) % polygon.size()]);
    sum += (a.x * b.y) - (b.x * a.y);
  }
  return sum;
}

bool hasTexture(const psx::present::EmitMemory &memory, std::uint32_t record, const ClippedWater::Texture &texture) {
  return memory.mem_r16(record + OverlayGroundGt3Gt4::kClutAt) == texture.clut &&
         memory.mem_r16(record + OverlayGroundGt3Gt4::kPageAt) == texture.texPage;
}

} // namespace

psx::gte::ProjectedVertex ClippedWater::vertex(const ViewClip::Projection &projection, const ClipPoint &point) {
  const ViewClip::Screen s = ViewClip::screen(projection, point);
  return psx::gte::ProjectedVertex::nearest(
      {static_cast<float>(s.x), static_cast<float>(s.y), static_cast<float>(point.viewZ), 0.0f, 0u});
}

psx::gpu::PacketBuffer<9> ClippedWater::triangle(const ViewClip::Projection &projection,
                                                 const std::array<const ClipPoint *, 3> &points,
                                                 const Texture &texture,
                                                 std::uint32_t code) {
  psx::gpu::PacketBuffer<9> packet;
  for (std::size_t v = 0; v < points.size(); ++v) {
    const ClipPoint &p = *points[v];
    const std::uint32_t colour = byte(p.r) | (byte(p.g) << 8u) | (byte(p.b) << 16u);
    const std::uint32_t attribute = v == 0 ? texture.clut : v == 1 ? texture.texPage : 0u;
    packet.store(v * 3, colour | (v == 0 ? code << 24u : 0u));
    packet.storeVertex((v * 3) + 1, vertex(projection, p));
    packet.store((v * 3) + 2, byte(p.u) | (byte(p.v) << 8u) | (attribute << 16u));
  }
  return packet;
}

std::optional<std::uint32_t> ClippedWater::groundBucket(Core &core, const ClipPolygon &quad) {
  psx::cpu::Gte &gte = core.gte();
  // A triangle's last corner stands for its fourth.
  for (std::size_t v = 0; v < 4; ++v) {
    const double depth = quad[std::min(v, quad.size() - 1)].viewZ;
    gte.writeData(psx::gte::kSz0 + static_cast<std::uint32_t>(v),
                  static_cast<std::uint32_t>(std::clamp(std::lround(depth), 0L, 0xFFFFL)));
  }
  gte.execute(psx::gte::kAvsz4);
  const auto depth = static_cast<std::int32_t>(gte.readData(psx::gte::kOtz));
  const std::int32_t bucket = OrderingTable::bucketOf(depth);
  if (bucket != OrderingTable::kNoBucket) {
    return static_cast<std::uint32_t>(bucket);
  }
  if (OrderingTable::compressDepth(depth) < OrderingTable::kNearestBucket) {
    return static_cast<std::uint32_t>(OrderingTable::kNearestBucket);
  }
  return std::nullopt;
}

bool ClippedWater::isShoreSurface(const psx::present::EmitMemory &memory, std::uint32_t record) {
  return hasTexture(memory, record, kShoreSurface);
}

bool ClippedWater::isShoreSeabed(const psx::present::EmitMemory &memory, std::uint32_t record) {
  return hasTexture(memory, record, kShoreSeabed);
}

ClippedWater::Placed ClippedWater::place(const psx::present::EmitMemory &memory, std::uint32_t record, bool quad) {
  Core &core = memory.core();
  const OverlayGroundGt3Gt4::Record read = OverlayGroundGt3Gt4::record(memory, record, quad);
  // Packet order runs in a Z; round the quad it is 0, 1, 3, 2.
  constexpr std::array<std::size_t, 4> kRound{0, 1, 3, 2};
  std::array<ModelPoint, 4> corners{};
  const auto count = static_cast<std::size_t>(read.corners);
  std::array<std::uint8_t, 4> texels{0xFF, 0xFF, 0, 0};
  for (std::size_t n = 0; n < count; ++n) {
    const OverlayGroundGt3Gt4::RecordCorner &corner = read.corner.at(quad ? kRound.at(n) : n);
    const auto u = static_cast<std::uint8_t>(corner.uv);
    const auto v = static_cast<std::uint8_t>(corner.uv >> 8);
    corners.at(n) = {.x = corner.x,
                     .y = corner.y,
                     .z = corner.z,
                     .u = u,
                     .v = v,
                     .r = static_cast<std::uint8_t>(corner.rgb),
                     .g = static_cast<std::uint8_t>(corner.rgb >> 8),
                     .b = static_cast<std::uint8_t>(corner.rgb >> 16)};
    texels = {std::min(texels[0], u), std::min(texels[1], v), std::max(texels[2], u), std::max(texels[3], v)};
  }
  const ViewClip::Projection projection = ViewClip::Projection::read(core.gte());
  const GteRawState gte = core.gte().saveRaw();
  // Placed by the GTE, whose rounding the neighbouring records share: placed exactly, a seam opens between them.
  const ClipPolygon polygon = ViewClip::place(core.gte(), std::span(corners).first(count));
  core.gte().restoreRaw(gte);
  return {.projection = projection, .polygon = polygon, .texels = texels};
}

ClipPolygon ClippedWater::shown(Core &core, const Placed &placed) {
  const psx::present::CullWindow window = tomba::wide_window::drawWindow(&core);
  const ClipPolygon part =
      ViewClip::visible(placed.projection,
                        placed.polygon,
                        {.left = static_cast<double>(window.left), .right = static_cast<double>(window.right)});
  return part.size() < 3 || area(placed.projection, part) <= 0.0 ? ClipPolygon() : part;
}

bool ClippedWater::drawDropped(const psx::present::EmitMemory &memory,
                               const ListCall &call,
                               std::uint32_t record,
                               bool quad) {
  Core &core = memory.core();
  const Placed placed = place(memory, record, quad);
  const GteRawState gte = core.gte().saveRaw();
  const std::optional<std::uint32_t> bucket = groundBucket(core, placed.polygon);
  core.gte().restoreRaw(gte);
  const ClipPolygon part = shown(core, placed);
  if (!bucket || part.empty()) {
    return false;
  }
  const OrderingTable table(memory, call.ot);
  for (std::size_t n = 1; n + 1 < part.size(); ++n) {
    const auto packet = triangle(placed.projection, {&part[0], &part[n], &part[n + 1]}, kShoreSurface, kBlendedGt3);
    if (ModSettings::betterWater()) {
      sessionOf(&core).waterSurface.shadeHosted(
          memory,
          {.ot = table.base(), .node = table.slot(*bucket), .after = true, .site = OverlayGroundGt3Gt4::kEntityLoop},
          WaterSurface::level(placed.polygon[0].y, placed.texels),
          packet.view());
    } else {
      core.hostPackets.insertAfter(core,
                                   table.slot(OrderingTable::kFarthestBucket),
                                   table.slot(*bucket),
                                   packet.view(),
                                   OverlayGroundGt3Gt4::kEntityLoop);
    }
  }
  return true;
}

} // namespace tomba::render

// game/render/sand_heap.cpp — SandHeap, see sand_heap.h.
#include "sand_heap.h"

#include "core.h"
#include "ground_card.h"
#include "guest_ordering_table.h"
#include "overlay_ground_gt3gt4.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace tomba::render {

namespace {

using math::Vec3;

// The flat records: page 0xC, CLUT 0x3D31, every corner on one texel.
constexpr std::uint16_t kPage = 0x000Cu;
constexpr std::uint16_t kFlatClut = 0x3D31u;
constexpr std::uint16_t kFlatTexel = 0xA7D0u;
// The filled pit's art: a heap seen from above, u 136..175, v 152..183.
constexpr std::uint32_t kSandClut = 0x3F31u;
constexpr double kArtU = 136.0;
constexpr double kArtV = 152.0;
constexpr double kArtWidth = 39.0;
constexpr double kArtHeight = 31.0;
// The opening's box in the world, and the heap over it.
constexpr double kLeft = 8576.0;
constexpr double kWidth = 768.0;
constexpr double kNear = 10048.0;
constexpr double kDepth = 512.0;
constexpr double kHeight = 150.0;
constexpr int kCuts = 5; // per record edge

struct Corner {
  Vec3 at{};
  std::array<double, 3> rgb{};
};

// The heap's height over a point of the opening: a cosine mound, level with the retail face at the opening's edge.
double heightAt(const Vec3 &at) {
  const double s = 2.0 * (at[0] - kLeft) / kWidth - 1.0;
  const double t = 2.0 * (at[2] - kNear) / kDepth - 1.0;
  const double out = std::min(1.0, std::hypot(s, t));
  return kHeight * (0.5 + 0.5 * std::cos(out * 3.14159265358979));
}

Corner mix(const std::array<Corner, 3> &of, double b, double c) {
  Corner out;
  const double a = 1.0 - b - c;
  for (std::size_t k = 0; k < 3; ++k) {
    out.at.at(k) = of[0].at.at(k) * a + of[1].at.at(k) * b + of[2].at.at(k) * c;
    out.rgb.at(k) = of[0].rgb.at(k) * a + of[1].rgb.at(k) * b + of[2].rgb.at(k) * c;
  }
  out.at[1] -= heightAt(out.at); // World Y points down
  return out;
}

std::uint32_t uvAt(const Vec3 &at) {
  const double u = kArtU + kArtWidth * std::clamp((at[0] - kLeft) / kWidth, 0.0, 1.0);
  const double v = kArtV + kArtHeight * std::clamp((at[2] - kNear) / kDepth, 0.0, 1.0);
  return static_cast<std::uint32_t>(std::lround(u)) | (static_cast<std::uint32_t>(std::lround(v)) << 8u);
}

std::uint32_t rgbOf(const Corner &corner) {
  std::uint32_t out = 0;
  for (std::size_t k = 0; k < 3; ++k) {
    out |= static_cast<std::uint32_t>(std::clamp(std::lround(corner.rgb.at(k)), 0L, 255L)) << (8u * k);
  }
  return out;
}

} // namespace

bool SandHeap::isFace(const psx::present::EmitMemory &memory, std::uint32_t record) {
  return memory.mem_r16(record + OverlayGroundGt3Gt4::kClutAt) == kFlatClut &&
         (memory.mem_r16(record + OverlayGroundGt3Gt4::kPageAt) & 0x1Fu) == kPage &&
         memory.mem_r16(record + 8u) == kFlatTexel && memory.mem_r16(record + 12u) == kFlatTexel;
}

std::uint32_t SandHeap::draw(const psx::present::EmitMemory &memory, const Draw &draw) {
  const OverlayGroundGt3Gt4::Record record = OverlayGroundGt3Gt4::record(memory, draw.record, draw.quad);
  std::array<Corner, 4> corners{};
  for (std::size_t i = 0; i < static_cast<std::size_t>(record.corners); ++i) {
    const OverlayGroundGt3Gt4::RecordCorner &from = record.corner.at(i);
    corners.at(i) = {.at = {static_cast<double>(from.x), static_cast<double>(from.y), static_cast<double>(from.z)},
                     .rgb = {static_cast<double>(from.rgb & 0xFFu),
                             static_cast<double>((from.rgb >> 8u) & 0xFFu),
                             static_cast<double>((from.rgb >> 16u) & 0xFFu)}};
  }
  psx::cpu::Gte &gte = memory.core().gte();
  const OrderingTable table(memory, draw.ot);
  const PacketPool packets(memory);
  std::uint32_t pool = draw.end;
  // A slot nearer than the flat face, which the heap covers.
  const std::uint32_t bucket = draw.bucket == 0u ? 0u : draw.bucket - 1u;
  const auto triangle = [&](const std::array<Corner, 3> &of) {
    const auto at = [&](int i, int k) {
      return mix(of, static_cast<double>(i) / kCuts, static_cast<double>(k) / kCuts);
    };
    for (int i = 0; i < kCuts; ++i) {
      for (int k = 0; i + k < kCuts; ++k) {
        // The cut's own triangle and, inside the edge, the one that squares it.
        const bool square = i + k + 1 < kCuts;
        const std::array<Corner, 4> cell{
            at(i, k), at(i + 1, k), at(i, k + 1), square ? at(i + 1, k + 1) : at(i, k + 1)};
        const ProjectedQuad quad = projectGround(gte, {cell[0].at, cell[1].at, cell[2].at, cell[3].at});
        if (!quad.valid) {
          continue;
        }
        pool = linkCardQuad(memory,
                            table,
                            packets,
                            pool,
                            bucket,
                            {.vertices = quad.vertices,
                             .uv = {uvAt(cell[0].at), uvAt(cell[1].at), uvAt(cell[2].at), uvAt(cell[3].at)},
                             .rgb = {rgbOf(cell[0]), rgbOf(cell[1]), rgbOf(cell[2]), rgbOf(cell[3])},
                             .clut = kSandClut << 16u,
                             .page = static_cast<std::uint32_t>(record.texPage) << 16u});
      }
    }
  };
  triangle({corners[0], corners[1], corners[2]});
  if (draw.quad) {
    triangle({corners[1], corners[3], corners[2]});
  }
  return pool;
}

} // namespace tomba::render

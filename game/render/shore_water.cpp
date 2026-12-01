// game/render/shore_water.cpp — ShoreWater. See shore_water.h.
#include "shore_water.h"

#include "guest_ordering_table.h"
#include "overlay_ground_gt3gt4.h"

#include <algorithm>
#include <cmath>

namespace tomba::render {
namespace {

constexpr std::uint16_t kSurfaceClut = 0x3AFF;
constexpr std::uint16_t kSurfacePage = 0x002F;
constexpr double kFullStrength = 128.0;

double strengthOf(std::uint32_t rgb) {
  const std::uint32_t top = std::max({rgb & 0xFFu, (rgb >> 8u) & 0xFFu, (rgb >> 16u) & 0xFFu});
  return std::min(1.0, static_cast<double>(top) / kFullStrength);
}

ShoreWater::Triangle triangle(const OverlayGroundGt3Gt4::Record &record, int a, int b, int c) {
  ShoreWater::Triangle t{};
  const std::array<int, 3> corners{a, b, c};
  for (std::size_t n = 0; n < corners.size(); ++n) {
    const OverlayGroundGt3Gt4::RecordCorner &corner = record.corner.at(static_cast<std::size_t>(corners[n]));
    t.x[n] = corner.x;
    t.z[n] = corner.z;
    t.strength[n] = strengthOf(corner.rgb);
  }
  t.minX = std::ranges::min(t.x);
  t.maxX = std::ranges::max(t.x);
  t.minZ = std::ranges::min(t.z);
  t.maxZ = std::ranges::max(t.z);
  return t;
}

} // namespace

void ShoreWater::note(const psx::present::EmitMemory &memory, std::uint32_t slot) {
  const std::uint32_t ot = OrderingTable::active(memory).base();
  if (ot != ot_) {
    ot_ = ot;
    ++generation_;
    std::erase_if(slots_, [this](const auto &entry) {
      return entry.second.generation + 1 < generation_;
    });
  }
  const auto found = slots_.find(slot);
  if (found != slots_.end()) {
    found->second.generation = generation_;
    return;
  }
  Slot noted{.generation = generation_, .triangles = {}};
  const std::uint32_t counts = memory.mem_r32(slot);
  std::uint32_t rec = slot + 4u;
  for (const bool quad : {false, true}) {
    const std::uint32_t count = quad ? (counts >> 16u) & 0xFFu : counts & 0xFFu;
    for (std::uint32_t n = 0; n < count; ++n) {
      const OverlayGroundGt3Gt4::Record record = OverlayGroundGt3Gt4::record(memory, rec, quad);
      rec += quad ? OverlayGroundGt3Gt4::kGt4Bytes : OverlayGroundGt3Gt4::kGt3Bytes;
      if (record.clut != kSurfaceClut || record.texPage != kSurfacePage) {
        continue;
      }
      noted.triangles.push_back(triangle(record, 0, 1, 2));
      if (quad) {
        noted.triangles.push_back(triangle(record, 1, 3, 2));
      }
    }
  }
  slots_.emplace(slot, std::move(noted));
}

double ShoreWater::strength(double x, double z) const {
  double strongest = 0.0;
  for (const auto &[address, slot] : slots_) {
    for (const Triangle &t : slot.triangles) {
      if (x < t.minX || x > t.maxX || z < t.minZ || z > t.maxZ) {
        continue;
      }
      // Barycentric weights of (x, z); inside when none is negative.
      const double d = (t.z[1] - t.z[2]) * (t.x[0] - t.x[2]) + (t.x[2] - t.x[1]) * (t.z[0] - t.z[2]);
      if (std::abs(d) < 1e-9) {
        continue;
      }
      const double w0 = ((t.z[1] - t.z[2]) * (x - t.x[2]) + (t.x[2] - t.x[1]) * (z - t.z[2])) / d;
      const double w1 = ((t.z[2] - t.z[0]) * (x - t.x[2]) + (t.x[0] - t.x[2]) * (z - t.z[2])) / d;
      const double w2 = 1.0 - w0 - w1;
      if (w0 < 0.0 || w1 < 0.0 || w2 < 0.0) {
        continue;
      }
      strongest = std::max(strongest, w0 * t.strength[0] + w1 * t.strength[1] + w2 * t.strength[2]);
    }
  }
  return strongest;
}

} // namespace tomba::render

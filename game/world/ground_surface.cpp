// game/world/ground_surface.cpp — GroundSurface, see ground_surface.h.
#include "world/ground_surface.h"

#include "core.h"
#include "overlay_ground_gt3gt4.h"

#include <cmath>
#include <unordered_set>

namespace tomba {
namespace {

// The area's ground map: s16 columns, s16 rows, then one s16 slot per cell (column * rows + row, -1 none); a slot,
// at map + 4 * slot, is a counts word (GT3 in bits 0-7, GT4 in 16-23) and the GT3 then GT4 records.
constexpr std::uint32_t kGroundMap = 0x800ECF78u;

} // namespace

GroundSurface::GroundSurface(Core &core) {
  const psx::present::EmitMemory memory(core);
  const std::uint32_t map = core.mem_r32(kGroundMap);
  const std::int32_t columns = core.mem_r16s(map);
  const std::int32_t rows = core.mem_r16s(map + 2u);
  const auto keep = [this](const OverlayGroundGt3Gt4::Record &record, int a, int b, int c) {
    const OverlayGroundGt3Gt4::RecordCorner &p = record.corner.at(static_cast<std::size_t>(a));
    const OverlayGroundGt3Gt4::RecordCorner &q = record.corner.at(static_cast<std::size_t>(b));
    const OverlayGroundGt3Gt4::RecordCorner &r = record.corner.at(static_cast<std::size_t>(c));
    // The y of (q - p) x (r - p): positive for a face drawn from above.
    const std::int64_t up =
        (static_cast<std::int64_t>(q.z - p.z) * (r.x - p.x)) - (static_cast<std::int64_t>(q.x - p.x) * (r.z - p.z));
    if (up > 0) {
      triangles_.push_back({.x = {p.x, q.x, r.x}, .y = {p.y, q.y, r.y}, .z = {p.z, q.z, r.z}});
    }
  };
  std::unordered_set<std::int32_t> seen;
  for (std::int32_t cell = 0; cell < columns * rows; ++cell) {
    const std::int32_t slot = core.mem_r16s(map + 4u + (static_cast<std::uint32_t>(cell) * 2u));
    if (slot < 0 || !seen.insert(slot).second) {
      continue;
    }
    const std::uint32_t at = map + (static_cast<std::uint32_t>(slot) * 4u);
    const std::uint32_t counts = core.mem_r32(at);
    std::uint32_t rec = at + 4u;
    for (std::uint32_t n = 0; n < (counts & 0xFFu); ++n, rec += OverlayGroundGt3Gt4::kGt3Bytes) {
      keep(OverlayGroundGt3Gt4::record(memory, rec, false), 0, 1, 2);
    }
    for (std::uint32_t n = 0; n < ((counts >> 16u) & 0xFFu); ++n, rec += OverlayGroundGt3Gt4::kGt4Bytes) {
      const OverlayGroundGt3Gt4::Record quad = OverlayGroundGt3Gt4::record(memory, rec, true);
      keep(quad, 0, 1, 2);
      keep(quad, 1, 3, 2);
    }
  }
}

std::optional<std::int32_t> GroundSurface::top(std::int32_t x, std::int32_t z) const {
  std::optional<double> highest;
  for (const Triangle &t : triangles_) {
    const double d = (static_cast<double>(t.z[1] - t.z[2]) * (t.x[0] - t.x[2])) +
                     (static_cast<double>(t.x[2] - t.x[1]) * (t.z[0] - t.z[2]));
    const double w0 = ((static_cast<double>(t.z[1] - t.z[2]) * (x - t.x[2])) +
                       (static_cast<double>(t.x[2] - t.x[1]) * (z - t.z[2]))) /
                      d;
    const double w1 = ((static_cast<double>(t.z[2] - t.z[0]) * (x - t.x[2])) +
                       (static_cast<double>(t.x[0] - t.x[2]) * (z - t.z[2]))) /
                      d;
    const double w2 = 1.0 - w0 - w1;
    if (w0 < 0.0 || w1 < 0.0 || w2 < 0.0) {
      continue;
    }
    const double y = (w0 * t.y[0]) + (w1 * t.y[1]) + (w2 * t.y[2]);
    if (!highest || y < *highest) {
      highest = y;
    }
  }
  if (!highest) {
    return std::nullopt;
  }
  return static_cast<std::int32_t>(std::lround(*highest));
}

} // namespace tomba

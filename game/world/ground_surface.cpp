// game/world/ground_surface.cpp — GroundSurface, see ground_surface.h.
#include "world/ground_surface.h"

#include "core.h"
#include "overlay_ground_gt3gt4.h"
#include "world/ground_map.h"

#include <cmath>

namespace tomba {

GroundSurface::GroundSurface(Core &core) {
  const psx::present::EmitMemory memory(core);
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
  GroundMap::forEachRecord(core, [&](std::uint32_t at, const render::ModelShape &shape) {
    const bool quad = shape.cornerCount == 4;
    const OverlayGroundGt3Gt4::Record record = OverlayGroundGt3Gt4::record(memory, at, quad);
    keep(record, 0, 1, 2);
    if (quad) {
      keep(record, 1, 3, 2);
    }
  });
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

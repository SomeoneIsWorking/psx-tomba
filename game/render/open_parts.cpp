// game/render/open_parts.cpp — OpenParts, see open_parts.h.
#include "open_parts.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

namespace tomba::render {

namespace {

// Each edge of a GT3 (0-1-2) and of a GT4 (0-1-3-2, the GPU's quad order).
constexpr std::array<std::array<int, 2>, 3> kTriangleEdges{{{0, 1}, {1, 2}, {2, 0}}};
constexpr std::array<std::array<int, 2>, 4> kQuadEdges{{{0, 1}, {1, 3}, {3, 2}, {2, 0}}};

using Vector = OpenParts::Vector;

std::uint64_t pointKey(const OpenParts::Point &point) {
  return (static_cast<std::uint64_t>(static_cast<std::uint16_t>(point[0])) << 32u) |
         (static_cast<std::uint64_t>(static_cast<std::uint16_t>(point[1])) << 16u) |
         static_cast<std::uint64_t>(static_cast<std::uint16_t>(point[2]));
}

OpenParts::Point pointOf(std::uint64_t key) {
  return {static_cast<std::int16_t>(static_cast<std::uint16_t>(key >> 32u)),
          static_cast<std::int16_t>(static_cast<std::uint16_t>(key >> 16u)),
          static_cast<std::int16_t>(static_cast<std::uint16_t>(key))};
}

Vector minus(const OpenParts::Point &a, const OpenParts::Point &b) {
  return {std::int64_t{a[0]} - b[0], std::int64_t{a[1]} - b[1], std::int64_t{a[2]} - b[2]};
}

Vector cross(const Vector &a, const Vector &b) {
  return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

std::int64_t dot(const Vector &a, const Vector &b) {
  return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]);
}

std::int64_t dot(const Vector &a, const OpenParts::Point &p) {
  return (a[0] * p[0]) + (a[1] * p[1]) + (a[2] * p[2]);
}

// The face's winding normal, from corners 0, 1, 2.
Vector winding(const std::array<OpenParts::Point, 4> &corners) {
  return cross(minus(corners[1], corners[0]), minus(corners[2], corners[0]));
}

// Corner colours are nibbles of the first two words, three channel bytes each: a GT3 keeps corner 1 in word 1's high
// nibbles and corner 2 in its low ones, a GT4 corner 1 in word 0's low nibbles and corner 2 in word 1's high ones.
void swapColours(std::span<std::byte> record, const ModelShape &shape) {
  for (std::size_t channel = 0; channel != 3; ++channel) {
    if (shape.cornerCount == 3) {
      std::byte &both = record[4 + channel];
      both = (both << 4u) | (both >> 4u);
    } else {
      std::byte &low = record[channel];
      std::byte &high = record[4 + channel];
      const std::byte corner1 = low & std::byte{0x0F};
      low = (low & std::byte{0xF0}) | (high >> 4u);
      high = (high & std::byte{0x0F}) | (corner1 << 4u);
    }
  }
}

} // namespace

void OpenParts::readFaces(const psx::present::EmitMemory &memory, std::span<const Run> runs) {
  faces_.clear();
  for (const Run &run : runs) {
    const ModelShape &shape = *run.shape;
    for (std::uint32_t index = 0; index != run.count; ++index) {
      Face face{.shape = &shape, .record = run.list + (index * shape.recordBytes), .corners = {}};
      for (int corner = 0; corner != shape.cornerCount; ++corner) {
        const ModelCorner &at = shape.corners.at(corner);
        face.corners.at(corner) = {static_cast<std::int16_t>(memory.mem_r16(face.record + at.x)),
                                   static_cast<std::int16_t>(memory.mem_r16(face.record + at.y)),
                                   static_cast<std::int16_t>(memory.mem_r16(face.record + at.z))};
      }
      faces_.push_back(face);
    }
  }
}

bool OpenParts::hasOpenEdge() {
  edges_.clear();
  for (const Face &face : faces_) {
    const std::span<const std::array<int, 2>> edges =
        face.shape->cornerCount == 4 ? std::span<const std::array<int, 2>>(kQuadEdges) : std::span(kTriangleEdges);
    for (const std::array<int, 2> &edge : edges) {
      const std::uint64_t from = pointKey(face.corners.at(edge[0]));
      const std::uint64_t to = pointKey(face.corners.at(edge[1]));
      edges_.push_back({std::min(from, to), std::max(from, to)});
    }
  }
  std::sort(edges_.begin(), edges_.end());
  for (std::size_t at = 0; at < edges_.size();) {
    std::size_t next = at + 1;
    while (next < edges_.size() && edges_[next] == edges_[at]) {
      ++next;
    }
    if (next - at == 1) {
      return true;
    }
    at = next;
  }
  return false;
}

bool OpenParts::addSupporting(Vector normal, const Point &on) {
  if (normal == Vector{}) {
    return false;
  }
  std::int64_t offset = dot(normal, on);
  bool above = false;
  bool below = false;
  for (const Point &point : points_) {
    const std::int64_t side = dot(normal, point) - offset;
    above = above || side > 0;
    below = below || side < 0;
    if (above && below) {
      return false;
    }
  }
  if (above) {
    normal = {-normal[0], -normal[1], -normal[2]};
  }
  const std::int64_t divisor = std::gcd(std::gcd(normal[0], normal[1]), normal[2]);
  normal = {normal[0] / divisor, normal[1] / divisor, normal[2] / divisor};
  offset = dot(normal, on);
  if (std::none_of(planes_.begin(), planes_.end(), [&](const Plane &known) {
        return known.normal == normal && known.offset == offset;
      })) {
    planes_.push_back({.normal = normal, .offset = offset});
  }
  return true;
}

OpenParts::Kind OpenParts::hullKind() {
  points_.clear();
  for (const Face &face : faces_) {
    points_.insert(points_.end(), face.corners.begin(), face.corners.begin() + face.shape->cornerCount);
  }
  std::sort(points_.begin(), points_.end());
  points_.erase(std::unique(points_.begin(), points_.end()), points_.end());
  planes_.clear();
  facePlane_.clear();
  // A convex part's faces each lie on a hull plane: one that has every corner on one side.
  for (const Face &face : faces_) {
    const Vector normal = winding(face.corners);
    if (!addSupporting(normal, face.corners[0])) {
      return Kind::Open;
    }
    const auto on = std::find_if(planes_.begin(), planes_.end(), [&](const Plane &plane) {
      return std::all_of(face.corners.begin(), face.corners.begin() + face.shape->cornerCount, [&](const Point &p) {
        return dot(plane.normal, p) == plane.offset;
      });
    });
    if (on == planes_.end()) {
      return Kind::Open;
    }
    facePlane_.push_back(static_cast<std::size_t>(on - planes_.begin()));
  }
  if (std::all_of(points_.begin(), points_.end(), [&](const Point &p) {
        return dot(planes_.front().normal, p) == planes_.front().offset;
      })) {
    return Kind::Open;
  }
  // A missing hull face borders the part's faces along their open edges.
  for (std::size_t at = 0; at < edges_.size();) {
    std::size_t next = at + 1;
    while (next < edges_.size() && edges_[next] == edges_[at]) {
      ++next;
    }
    if (next - at == 1) {
      const Point from = pointOf(edges_[at][0]);
      const Point to = pointOf(edges_[at][1]);
      for (const Point &third : points_) {
        static_cast<void>(addSupporting(cross(minus(to, from), minus(third, from)), from));
      }
    }
    at = next;
  }
  return Kind::Convex;
}

void OpenParts::closeHull(std::vector<Cap> &caps) const {
  for (std::size_t missing = 0; missing != planes_.size(); ++missing) {
    if (std::find(facePlane_.begin(), facePlane_.end(), missing) != facePlane_.end()) {
      continue;
    }
    const Plane &plane = planes_[missing];
    const double length = static_cast<double>(dot(plane.normal, plane.normal));
    for (std::size_t index = 0; index != faces_.size(); ++index) {
      const Face &face = faces_[index];
      const Vector &outward = planes_[facePlane_[index]].normal;
      // Only the faces behind the missing one cover it, each point of it once.
      if (dot(outward, plane.normal) >= 0) {
        continue;
      }
      Cap cap{.shape = face.shape, .record = face.record, .corners = {}, .swapped = false};
      for (int corner = 0; corner != face.shape->cornerCount; ++corner) {
        const Point &from = face.corners.at(corner);
        const double depth = static_cast<double>(dot(plane.normal, from) - plane.offset) / length;
        for (std::size_t axis = 0; axis != 3; ++axis) {
          cap.corners.at(corner).at(axis) = static_cast<std::int16_t>(
              std::lround(static_cast<double>(from.at(axis)) - (depth * static_cast<double>(plane.normal.at(axis)))));
        }
      }
      const std::int64_t capFacing = dot(winding(cap.corners), plane.normal);
      if (capFacing == 0) {
        continue;
      }
      if ((capFacing > 0) != (dot(winding(face.corners), outward) > 0)) {
        std::swap(cap.corners[1], cap.corners[2]);
        cap.swapped = true;
      }
      caps.push_back(cap);
    }
  }
}

OpenParts::Part OpenParts::classify(const psx::present::EmitMemory &memory, std::span<const Run> runs) {
  readFaces(memory, runs);
  std::uint64_t key = runs.front().list;
  std::uint64_t geometry = 0xCBF29CE484222325ull;
  for (const Run &run : runs) {
    key = (key << 8u) ^ run.count;
  }
  for (const Face &face : faces_) {
    for (const Point &corner : face.corners) {
      geometry = (geometry ^ pointKey(corner)) * 0x100000001B3ull;
    }
  }
  Entry &entry = parts_[key];
  if (entry.geometry != geometry) {
    entry.geometry = geometry;
    entry.caps.clear();
    entry.kind = hasOpenEdge() ? hullKind() : Kind::Closed;
    if (entry.kind == Kind::Convex) {
      closeHull(entry.caps);
    }
  }
  return {.kind = entry.kind, .caps = entry.caps};
}

void OpenParts::capRecord(const psx::present::EmitMemory &memory, const Cap &cap, std::span<std::byte> out) {
  const ModelShape &shape = *cap.shape;
  for (std::uint32_t word = 0; word != shape.recordBytes; word += 4u) {
    const std::uint32_t value = memory.mem_r32(cap.record + word);
    std::memcpy(&out[word], &value, sizeof(value));
  }
  for (int corner = 0; corner != shape.cornerCount; ++corner) {
    const ModelCorner &at = shape.corners.at(corner);
    const Point &point = cap.corners.at(corner);
    std::memcpy(&out[at.x], point.data(), sizeof(std::int16_t));
    std::memcpy(&out[at.y], &point[1], sizeof(std::int16_t));
    std::memcpy(&out[at.z], &point[2], sizeof(std::int16_t));
  }
  if (cap.swapped) {
    std::array<std::byte, 2> uv{};
    std::memcpy(uv.data(), &out[shape.corners[1].uv], uv.size());
    std::memcpy(&out[shape.corners[1].uv], &out[shape.corners[2].uv], uv.size());
    std::memcpy(&out[shape.corners[2].uv], uv.data(), uv.size());
    swapColours(out, shape);
  }
}

void OpenParts::link(const psx::present::EmitMemory &memory,
                     const Hosted &record,
                     const psx::present::EmitMemory &hosted,
                     std::uint32_t bucket) {
  std::array<std::uint32_t, kMaxWords> body{};
  std::array<psx::gte::WordPlace, kMaxWords> places{};
  hosted.readWords(record.pool + 4u, std::span(body).first(record.words));
  hosted.readPlaces(record.pool + 4u, std::span(places).first(record.words));
  const OrderingTable table(memory, record.ot);
  Core &core = memory.core();
  core.hostPackets.insertAfter(core,
                               table.slot(OrderingTable::kFarthestBucket),
                               table.slot(bucket),
                               {std::span(body).first(record.words), std::span(places).first(record.words)},
                               record.site);
}

} // namespace tomba::render

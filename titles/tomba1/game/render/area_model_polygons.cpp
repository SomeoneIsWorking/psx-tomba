#include "area_model_polygons.h"

#include "area_model_blocks.h"
#include "core.h"

#include <algorithm>
#include <cstring>

namespace tomba1 {
namespace {

// A model block: four record groups (flat triangles, flat quads, gouraud triangles, gouraud quads), each a count and
// its records.
constexpr std::uint32_t kGroups = 4;
// A record's command byte: a textured polygon, bit 3 a quad, bit 4 gouraud.
constexpr std::uint8_t kCommandMask = 0xE0u;
constexpr std::uint8_t kTexturedPolygon = 0x20u;

template <class T> void put(std::vector<std::uint8_t> &out, const T &value) {
  const std::size_t at = out.size();
  out.resize(at + sizeof value);
  std::memcpy(out.data() + at, &value, sizeof value);
}

} // namespace

std::optional<std::vector<ModelPolygon>> ModelPolygon::read(Core &core, std::uint32_t model, int side) {
  const std::uint32_t blocks = core.mem_r8(model);
  std::vector<ModelPolygon> polygons;
  for (std::uint32_t block = 0; block < blocks; ++block) {
    std::uint32_t at = AreaModelList::block(core, model, block);
    for (std::uint32_t group = 0; group < kGroups; ++group) {
      const std::uint32_t count = core.mem_r32(at);
      at += 4u;
      const int corners = (group & 1u) != 0u ? 4 : 3;
      const bool gouraud = group >= 2u;
      if (count > 4000u) {
        return std::nullopt;
      }
      for (std::uint32_t record = 0; record < count; ++record) {
        ModelPolygon q;
        q.clut = core.mem_r16(at);
        q.tpage = core.mem_r16(at + 2u);
        q.colour[0] = core.mem_r32(at + 4u);
        q.command = static_cast<std::uint8_t>(q.colour[0] >> 24);
        q.corners = corners;
        q.gouraud = gouraud;
        if (((q.command & kQuadBit) != 0) != (corners == 4) || ((q.command & kGouraudBit) != 0) != gouraud ||
            (q.command & kCommandMask) != kTexturedPolygon) {
          return std::nullopt;
        }
        at += 8u;
        for (int j = 1; j < corners; ++j) {
          if (gouraud) {
            q.colour[j] = core.mem_r32(at);
            at += 4u;
          } else {
            q.colour[j] = q.colour[0];
          }
        }
        q.x0 = q.y0 = q.z0 = q.u0 = q.v0 = 1 << 30;
        q.x1 = q.y1 = q.z1 = q.u1 = q.v1 = -(1 << 30);
        for (int j = 0; j < corners; ++j) {
          ModelVertex &v = q.v[j];
          const int x = static_cast<std::int16_t>(core.mem_r16(at));
          if (x < -16000 || x > 16000) {
            return std::nullopt;
          }
          v.x = static_cast<std::int16_t>(side * x);
          v.y = static_cast<std::int16_t>(core.mem_r16(at + 2u));
          v.z = static_cast<std::int16_t>(core.mem_r16(at + 4u));
          v.u = core.mem_r8(at + 6u);
          v.v = core.mem_r8(at + 7u);
          at += 8u;
          q.x0 = std::min<int>(q.x0, v.x);
          q.x1 = std::max<int>(q.x1, v.x);
          q.y0 = std::min<int>(q.y0, v.y);
          q.y1 = std::max<int>(q.y1, v.y);
          q.z0 = std::min<int>(q.z0, v.z);
          q.z1 = std::max<int>(q.z1, v.z);
          q.u0 = std::min<int>(q.u0, v.u);
          q.u1 = std::max<int>(q.u1, v.u);
          q.v0 = std::min<int>(q.v0, v.v);
          q.v1 = std::max<int>(q.v1, v.v);
        }
        polygons.push_back(q);
      }
    }
  }
  return polygons;
}

void ModelBlock::add(const ModelPolygon &polygon, int side) {
  Group &group = groups_[(polygon.gouraud ? 2u : 0u) + (polygon.corners == 4 ? 1u : 0u)];
  ++group.count;
  put(group.records, polygon.clut);
  put(group.records, polygon.tpage);
  put(group.records, (polygon.colour[0] & 0xFFFFFFu) | static_cast<std::uint32_t>(polygon.command) << 24);
  const auto corners = static_cast<std::size_t>(polygon.corners);
  for (std::size_t j = 1; polygon.gouraud && j < corners; ++j) {
    put(group.records, polygon.colour[j] & 0xFFFFFFu);
  }
  for (std::size_t j = 0; j < corners; ++j) {
    ModelVertex v = polygon.v[j];
    v.x = static_cast<std::int16_t>(side * v.x);
    put(group.records, v);
  }
}

void ModelBlock::write(std::span<std::uint8_t> out) const {
  std::ranges::fill(out, std::uint8_t{0});
  std::size_t at = 0;
  for (const Group &group : groups_) {
    std::memcpy(out.data() + at, &group.count, sizeof group.count);
    at += sizeof group.count;
    std::ranges::copy(group.records, out.begin() + static_cast<std::ptrdiff_t>(at));
    at += group.records.size();
  }
}

} // namespace tomba1

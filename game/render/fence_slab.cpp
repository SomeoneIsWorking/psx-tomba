// game/render/fence_slab.cpp — FenceSlab. See fence_slab.h.
#include "fence_slab.h"

#include "core.h"
#include "guest_ordering_table.h"

#include <cmath>
#include <cstddef>

namespace tomba::render {
namespace {

using math::Vec3;

// A00's rail fence: 4bpp page 9, CLUT (800,191), texels u 216-254, v 232-255.
constexpr GroundCard::Art kFence{.clut = 0x2FF2u, .page = 0x0009u, .u0 = 216, .v0 = 232, .u1 = 254, .v1 = 255};
// The slab's depth, in the art's texels.
constexpr double kThicknessTexels = 3.0;
// Walls in the shade of the face's colour, as a side turned from the light.
constexpr std::uint32_t kWallShade = 3u;
constexpr std::uint32_t kWallShadeDivisor = 4u;

} // namespace

bool FenceSlab::isFence(const psx::present::EmitMemory &memory, std::uint32_t record) {
  return GroundCard::artOf(memory, record) == kFence;
}

const std::vector<FenceSlab::Edge> &FenceSlab::edges(Core &core) {
  if (!texels_.read(core, kFence)) {
    return edges_;
  }
  edges_.clear();
  const int width = texels_.width();
  const int height = texels_.height();
  const auto opaque = [this](int s, int t) {
    return texels_.opaque(s, t);
  };
  const auto u8 = [](int v) {
    return static_cast<std::uint8_t>(v);
  };
  // Edges between columns s-1 and s, merged down the rows while the opaque side stays the same.
  for (int s = 0; s <= width; ++s) {
    for (int t = 0; t < height;) {
      const bool left = opaque(s - 1, t);
      if (left == opaque(s, t)) {
        ++t;
        continue;
      }
      int end = t + 1;
      while (end < height && opaque(s - 1, end) == left && opaque(s, end) != left) {
        ++end;
      }
      const int column = left ? s - 1 : s;
      edges_.push_back({.from = {static_cast<double>(s), static_cast<double>(t)},
                        .to = {static_cast<double>(s), static_cast<double>(end)},
                        .outward = {left ? 1.0 : -1.0, 0.0},
                        .uvFrom = {u8(kFence.u0 + column), u8(kFence.v0 + t)},
                        .uvTo = {u8(kFence.u0 + column), u8(kFence.v0 + end)}});
      t = end;
    }
  }
  // Edges between rows t-1 and t, merged along the columns.
  for (int t = 0; t <= height; ++t) {
    for (int s = 0; s < width;) {
      const bool above = opaque(s, t - 1);
      if (above == opaque(s, t)) {
        ++s;
        continue;
      }
      int end = s + 1;
      while (end < width && opaque(end, t - 1) == above && opaque(end, t) != above) {
        ++end;
      }
      const int row = above ? t - 1 : t;
      edges_.push_back({.from = {static_cast<double>(s), static_cast<double>(t)},
                        .to = {static_cast<double>(end), static_cast<double>(t)},
                        .outward = {0.0, above ? 1.0 : -1.0},
                        .uvFrom = {u8(kFence.u0 + s), u8(kFence.v0 + row)},
                        .uvTo = {u8(kFence.u0 + end), u8(kFence.v0 + row)}});
      s = end;
    }
  }
  return edges_;
}

std::uint32_t FenceSlab::draw(const psx::present::EmitMemory &memory, const Draw &draw) {
  Core &core = memory.core();
  psx::cpu::Gte &gte = core.gte();
  const GroundCard card(memory, draw.record);
  const Vec3 viewer = groundEye(memory);
  const Vec3 rise = math::scale(card.normalToward(viewer), 0.5 * kThicknessTexels * card.texel());

  // The record's own packet becomes the slab's near face.
  const ProjectedQuad face = projectGround(gte,
                                           {math::add(card.corner(0), rise),
                                            math::add(card.corner(1), rise),
                                            math::add(card.corner(2), rise),
                                            math::add(card.corner(3), rise)});
  if (!face.valid) {
    return draw.end;
  }
  constexpr std::array<std::uint32_t, 4> kVertexWords{8u, 20u, 32u, 44u};
  for (std::size_t i = 0; i < 4; ++i) {
    memory.storeVertex(draw.packet + kVertexWords[i], face.vertices[i]);
  }

  const std::uint32_t rgb = memory.mem_r32(draw.packet + 4u) & 0xFFFFFFu;
  std::uint32_t shaded = 0;
  for (std::uint32_t channel = 0; channel < 24u; channel += 8u) {
    shaded |= ((((rgb >> channel) & 0xFFu) * kWallShade) / kWallShadeDivisor) << channel;
  }
  const std::uint32_t clut = memory.mem_r32(draw.packet + 12u) & 0xFFFF0000u;
  const std::uint32_t page = memory.mem_r32(draw.packet + 24u) & 0xFFFF0000u;
  const Vec3 acrossS = math::normalised(math::subtract(card.at(1.0, 0.0), card.at(0.0, 0.0)));
  const Vec3 acrossT = math::normalised(math::subtract(card.at(0.0, 1.0), card.at(0.0, 0.0)));
  const OrderingTable table(memory, draw.ot);
  const PacketPool packets(memory);
  std::uint32_t pool = draw.end;
  for (const Edge &edge : edges(core)) {
    const Vec3 from = card.at(edge.from[0], edge.from[1]);
    const Vec3 to = card.at(edge.to[0], edge.to[1]);
    const Vec3 outward = math::add(math::scale(acrossS, edge.outward[0]), math::scale(acrossT, edge.outward[1]));
    if (math::dot(outward, math::subtract(viewer, math::lerp(from, to, 0.5))) <= 0.0) {
      continue;
    }
    const ProjectedQuad wall = projectGround(
        gte, {math::add(from, rise), math::add(to, rise), math::subtract(from, rise), math::subtract(to, rise)});
    if (!wall.valid) {
      continue;
    }
    const std::uint32_t uvFrom = edge.uvFrom[0] | (static_cast<std::uint32_t>(edge.uvFrom[1]) << 8u);
    const std::uint32_t uvTo = edge.uvTo[0] | (static_cast<std::uint32_t>(edge.uvTo[1]) << 8u);
    pool = linkCardQuad(memory,
                        table,
                        packets,
                        pool,
                        draw.bucket,
                        {.vertices = wall.vertices,
                         .uv = {uvFrom, uvTo, uvFrom, uvTo},
                         .rgb = {shaded, shaded, shaded, shaded},
                         .clut = clut,
                         .page = page});
  }
  return pool;
}

} // namespace tomba::render

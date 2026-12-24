// game/render/ground_card.cpp — GroundCard. See ground_card.h.
#include "ground_card.h"

#include "core.h"
#include "gpu_device.h"
#include "guest_ordering_table.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace tomba::render {
namespace {

using math::Vec3;

constexpr std::uint32_t kCamera = 0x1F8000F8u; // the ground draw's GTE control block (SceneryWalk)
constexpr std::uint32_t kRtpt = 0x4A280030u;
constexpr std::uint32_t kRtps = 0x4A180001u;
constexpr std::uint32_t kQuadWords = 12u;
constexpr std::uint32_t kQuadBytes = (kQuadWords + 1u) * 4u;
constexpr std::uint32_t kGouraudTexturedQuad = 0x3Cu;

std::array<std::uint32_t, 4> cornerUvs(const psx::present::EmitMemory &memory, std::uint32_t record) {
  return {memory.mem_r32(record + 8u) & 0xFFFFu,
          memory.mem_r32(record + 12u) & 0xFFFFu,
          memory.mem_r32(record + 16u) & 0xFFFFu,
          memory.mem_r32(record + 16u) >> 16u};
}

std::uint32_t half(std::int32_t v) {
  return static_cast<std::uint16_t>(static_cast<std::int16_t>(v));
}

} // namespace

GroundCard::Art GroundCard::artOf(const psx::present::EmitMemory &memory, std::uint32_t record) {
  Art art{.clut = static_cast<std::uint16_t>(memory.mem_r32(record + 8u) >> 16u),
          .page = static_cast<std::uint16_t>(memory.mem_r32(record + 12u) >> 16u),
          .u0 = 0xFF,
          .v0 = 0xFF};
  for (const std::uint32_t uv : cornerUvs(memory, record)) {
    const auto u = static_cast<std::uint8_t>(uv & 0xFFu);
    const auto v = static_cast<std::uint8_t>(uv >> 8u);
    art.u0 = std::min(art.u0, u);
    art.v0 = std::min(art.v0, v);
    art.u1 = std::max(art.u1, u);
    art.v1 = std::max(art.v1, v);
  }
  return art;
}

GroundCard::GroundCard(const psx::present::EmitMemory &memory, std::uint32_t record) : art_(artOf(memory, record)) {
  constexpr std::array<std::uint32_t, 4> kXy{20u, 28u, 32u, 40u};
  const std::array<std::uint32_t, 4> z{memory.mem_r32(record + 24u) & 0xFFFFu,
                                       memory.mem_r32(record + 24u) >> 16u,
                                       memory.mem_r32(record + 36u) & 0xFFFFu,
                                       memory.mem_r32(record + 36u) >> 16u};
  const std::array<std::uint32_t, 4> uv = cornerUvs(memory, record);
  for (std::size_t i = 0; i < 4; ++i) {
    const std::uint32_t xy = memory.mem_r32(record + kXy[i]);
    corners_[i] = {static_cast<double>(static_cast<std::int16_t>(xy & 0xFFFFu)),
                   static_cast<double>(static_cast<std::int16_t>(xy >> 16u)),
                   static_cast<double>(static_cast<std::int16_t>(z[i]))};
    texels_[i] = {static_cast<double>((uv[i] & 0xFFu) - art_.u0), static_cast<double>((uv[i] >> 8u) - art_.v0)};
  }
  maps_ = {mapOf({0u, 1u, 2u}), mapOf({1u, 2u, 3u})};
}

GroundCard::TexelMap GroundCard::mapOf(const std::array<std::size_t, 3> &triangle) const {
  const auto [a, b, c] = triangle;
  const Texel ab{texels_[b][0] - texels_[a][0], texels_[b][1] - texels_[a][1]};
  const Texel ac{texels_[c][0] - texels_[a][0], texels_[c][1] - texels_[a][1]};
  const double area = ab[0] * ac[1] - ab[1] * ac[0];
  const Vec3 toB = math::subtract(corners_[b], corners_[a]);
  const Vec3 toC = math::subtract(corners_[c], corners_[a]);
  TexelMap map;
  map.perS = math::scale(math::subtract(math::scale(toB, ac[1]), math::scale(toC, ab[1])), 1.0 / area);
  map.perT = math::scale(math::subtract(math::scale(toC, ab[0]), math::scale(toB, ac[0])), 1.0 / area);
  map.origin = math::subtract(corners_[a],
                              math::add(math::scale(map.perS, texels_[a][0]), math::scale(map.perT, texels_[a][1])));
  return map;
}

Vec3 GroundCard::at(double s, double t) const {
  // Which side of the triangles' shared edge the texel lies on, against the first triangle's corner.
  const Texel &p = texels_[1];
  const Texel &q = texels_[2];
  const auto side = [&](double u, double v) {
    return (q[0] - p[0]) * (v - p[1]) - (q[1] - p[1]) * (u - p[0]);
  };
  const TexelMap &map = maps_[side(s, t) * side(texels_[0][0], texels_[0][1]) >= 0.0 ? 0u : 1u];
  return math::add(map.origin, math::add(math::scale(map.perS, s), math::scale(map.perT, t)));
}

double GroundCard::texel() const {
  return math::length(maps_[0].perS);
}

Vec3 GroundCard::normalToward(const Vec3 &viewer) const {
  const Vec3 normal = math::normalised(
      math::cross(math::subtract(corners_[1], corners_[0]), math::subtract(corners_[2], corners_[0])));
  return math::dot(normal, math::subtract(viewer, corners_[0])) < 0.0 ? math::scale(normal, -1.0) : normal;
}

bool CardTexels::read(Core &core, const GroundCard::Art &art) {
  const int pageX = (art.page & 0xF) * 64;
  const int pageY = ((art.page >> 4) & 1) * 256;
  width_ = art.u1 - art.u0;
  height_ = art.v1 - art.v0;
  rowWords_ = width_ / 4 + 2;
  firstU_ = art.u0 % 4;
  // The CLUT row, then the art's rows of 4-bit texels: read, not settled, so the device draws nothing for them.
  const psx::gpu::DeviceVram vram = core.gpuDevice().vram();
  std::vector<std::uint16_t> words(16u + static_cast<std::size_t>(rowWords_ * height_));
  vram.read({(art.clut & 0x3F) * 16, (art.clut >> 6) & 0x1FF, 16, 1}, std::span(words).first(16u));
  vram.read({pageX + art.u0 / 4, pageY + art.v0, rowWords_, height_}, std::span(words).subspan(16u));
  if (words == words_) {
    return false;
  }
  words_ = std::move(words);
  return true;
}

bool CardTexels::opaque(int s, int t) const {
  if (s < 0 || t < 0 || s >= width_ || t >= height_) {
    return false;
  }
  const int u = firstU_ + s;
  const std::uint32_t word = words_.at(16u + static_cast<std::size_t>((t * rowWords_) + (u / 4)));
  const std::uint32_t index = (word >> ((u % 4) * 4)) & 0xFu;
  return words_.at(index) != 0u;
}

Vec3 groundEye(const psx::present::EmitMemory &memory) {
  std::array<Vec3, 3> rotation{};
  for (std::size_t i = 0; i < 9; ++i) {
    rotation[i / 3][i % 3] = memory.mem_r16s(kCamera + static_cast<std::uint32_t>(i * 2u)) / 4096.0;
  }
  Vec3 t{};
  for (std::size_t i = 0; i < 3; ++i) {
    t[i] = static_cast<double>(
        static_cast<std::int32_t>(memory.mem_r32(kCamera + 0x14u + static_cast<std::uint32_t>(i * 4u))));
  }
  Vec3 out{};
  for (std::size_t c = 0; c < 3; ++c) {
    out[c] = -(rotation[0][c] * t[0] + rotation[1][c] * t[1] + rotation[2][c] * t[2]);
  }
  return out;
}

ProjectedQuad projectGround(psx::cpu::Gte &gte, const std::array<Vec3, 4> &points) {
  const auto load = [&](std::uint32_t slot, const Vec3 &p) {
    gte.writeData(slot * 2u,
                  half(static_cast<std::int32_t>(std::lround(p[0]))) |
                      (half(static_cast<std::int32_t>(std::lround(p[1]))) << 16u));
    gte.writeData(slot * 2u + 1u, half(static_cast<std::int32_t>(std::lround(p[2]))));
  };
  ProjectedQuad out;
  load(0, points[0]);
  load(1, points[1]);
  load(2, points[2]);
  gte.execute(kRtpt);
  if (static_cast<std::int32_t>(gte.readControl(31)) < 0) {
    return out;
  }
  for (std::uint32_t k = 0; k < 3; ++k) {
    out.vertices[k] = gte.projected(k);
  }
  load(0, points[3]);
  gte.execute(kRtps);
  if (static_cast<std::int32_t>(gte.readControl(31)) < 0) {
    return out;
  }
  out.vertices[3] = gte.projected(2);
  out.valid = true;
  return out;
}

std::uint32_t linkCardQuad(const psx::present::EmitMemory &memory,
                           const OrderingTable &table,
                           const PacketPool &packets,
                           std::uint32_t pool,
                           std::uint32_t bucket,
                           const CardQuad &quad) {
  packets.reserve(pool, kQuadBytes);
  table.link({.packet = pool, .words = kQuadWords, .bucket = bucket});
  memory.mem_w32(pool + 4u, (kGouraudTexturedQuad << 24u) | quad.rgb[0]);
  memory.storeVertex(pool + 8u, quad.vertices[0]);
  memory.mem_w32(pool + 12u, quad.clut | quad.uv[0]);
  memory.mem_w32(pool + 16u, quad.rgb[1]);
  memory.storeVertex(pool + 20u, quad.vertices[1]);
  memory.mem_w32(pool + 24u, quad.page | quad.uv[1]);
  memory.mem_w32(pool + 28u, quad.rgb[2]);
  memory.storeVertex(pool + 32u, quad.vertices[2]);
  memory.mem_w32(pool + 36u, quad.uv[2]);
  memory.mem_w32(pool + 40u, quad.rgb[3]);
  memory.storeVertex(pool + 44u, quad.vertices[3]);
  memory.mem_w32(pool + 48u, quad.uv[3]);
  return pool + kQuadBytes;
}

} // namespace tomba::render

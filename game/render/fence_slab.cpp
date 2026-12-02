// game/render/fence_slab.cpp — FenceSlab. See fence_slab.h.
#include "fence_slab.h"

#include "core.h"
#include "gpu_device.h"
#include "guest_ordering_table.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace tomba::render {
namespace {

// A00's rail fence: 4bpp page 9, CLUT (800,191), texels u 216-254, v 232-255.
constexpr std::uint16_t kFenceClut = 0x2FF2u;
constexpr std::uint16_t kFencePage = 0x0009u;
constexpr std::uint8_t kFenceU0 = 216;
constexpr std::uint8_t kFenceV0 = 232;
constexpr std::uint8_t kFenceU1 = 254;
constexpr std::uint8_t kFenceV1 = 255;
// The slab's depth, in the art's texels.
constexpr double kThicknessTexels = 3.0;
// Walls in the shade of the face's colour, as a side turned from the light.
constexpr std::uint32_t kWallShade = 3u;
constexpr std::uint32_t kWallShadeDivisor = 4u;

constexpr std::uint32_t kCamera = 0x1F8000F8u; // the ground draw's GTE control block (entityLoop)
constexpr std::uint32_t kRtpt = 0x4A280030u;
constexpr std::uint32_t kRtps = 0x4A180001u;
constexpr std::uint32_t kQuadWords = 12u;
constexpr std::uint32_t kQuadBytes = (kQuadWords + 1u) * 4u;
constexpr std::uint32_t kGouraudTexturedQuad = 0x3Cu;
constexpr std::size_t kVramWidth = 1024u;

using Vec = std::array<double, 3>;

Vec add(const Vec &a, const Vec &b) {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
Vec subtract(const Vec &a, const Vec &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Vec scale(const Vec &a, double s) {
  return {a[0] * s, a[1] * s, a[2] * s};
}
Vec lerp(const Vec &a, const Vec &b, double t) {
  return add(a, scale(subtract(b, a), t));
}
double dot(const Vec &a, const Vec &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
Vec cross(const Vec &a, const Vec &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double length(const Vec &a) {
  return std::sqrt(dot(a, a));
}
Vec normalised(const Vec &a) {
  return scale(a, 1.0 / length(a));
}

std::uint32_t half(std::int32_t v) {
  return static_cast<std::uint16_t>(static_cast<std::int16_t>(v));
}

// The art's corners in world space, as the record's UVs name them: P(s, t) over s in [0, width], t in [0, height].
class Surface {
public:
  Surface(const psx::present::EmitMemory &memory, std::uint32_t record) {
    constexpr std::array<std::uint32_t, 4> kXy{20u, 28u, 32u, 40u};
    const std::array<std::uint32_t, 4> z{memory.mem_r32(record + 24u) & 0xFFFFu,
                                         memory.mem_r32(record + 24u) >> 16u,
                                         memory.mem_r32(record + 36u) & 0xFFFFu,
                                         memory.mem_r32(record + 36u) >> 16u};
    const std::array<std::uint32_t, 4> uv{memory.mem_r32(record + 8u) & 0xFFFFu,
                                          memory.mem_r32(record + 12u) & 0xFFFFu,
                                          memory.mem_r32(record + 16u) & 0xFFFFu,
                                          memory.mem_r32(record + 16u) >> 16u};
    for (std::size_t i = 0; i < 4; ++i) {
      const std::uint32_t xy = memory.mem_r32(record + kXy[i]);
      corners_[i] = {static_cast<double>(static_cast<std::int16_t>(xy & 0xFFFFu)),
                     static_cast<double>(static_cast<std::int16_t>(xy >> 16u)),
                     static_cast<double>(static_cast<std::int16_t>(z[i]))};
      const bool right = (uv[i] & 0xFFu) != kFenceU0;
      const bool bottom = (uv[i] >> 8u) != kFenceV0;
      byUv_[(bottom ? 2u : 0u) + (right ? 1u : 0u)] = corners_[i];
    }
  }
  [[nodiscard]] const Vec &corner(std::size_t i) const {
    return corners_[i];
  }
  [[nodiscard]] Vec at(double s, double t) const {
    const double width = kFenceU1 - kFenceU0;
    const double height = kFenceV1 - kFenceV0;
    return lerp(lerp(byUv_[0], byUv_[1], s / width), lerp(byUv_[2], byUv_[3], s / width), t / height);
  }
  // World units per texel across the art.
  [[nodiscard]] double texel() const {
    return length(subtract(byUv_[1], byUv_[0])) / (kFenceU1 - kFenceU0);
  }

private:
  std::array<Vec, 4> corners_{};
  std::array<Vec, 4> byUv_{}; // top-left, top-right, bottom-left, bottom-right
};

struct Projected {
  std::array<psx::gte::ProjectedVertex, 4> vertices{};
  bool valid = false;
};

// Four world points under the camera the entity loop loaded.
Projected project(psx::cpu::Gte &gte, const std::array<Vec, 4> &points) {
  const auto load = [&](std::uint32_t slot, const Vec &p) {
    gte.writeData(slot * 2u,
                  half(static_cast<std::int32_t>(std::lround(p[0]))) |
                      (half(static_cast<std::int32_t>(std::lround(p[1]))) << 16u));
    gte.writeData(slot * 2u + 1u, half(static_cast<std::int32_t>(std::lround(p[2]))));
  };
  Projected out;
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

Vec eye(const psx::present::EmitMemory &memory) {
  std::array<Vec, 3> rotation{};
  for (std::size_t i = 0; i < 9; ++i) {
    rotation[i / 3][i % 3] = memory.mem_r16s(kCamera + static_cast<std::uint32_t>(i * 2u)) / 4096.0;
  }
  Vec t{};
  for (std::size_t i = 0; i < 3; ++i) {
    t[i] = static_cast<double>(
        static_cast<std::int32_t>(memory.mem_r32(kCamera + 0x14u + static_cast<std::uint32_t>(i * 4u))));
  }
  Vec out{};
  for (std::size_t c = 0; c < 3; ++c) {
    out[c] = -(rotation[0][c] * t[0] + rotation[1][c] * t[1] + rotation[2][c] * t[2]);
  }
  return out;
}

} // namespace

bool FenceSlab::isFence(const psx::present::EmitMemory &memory, std::uint32_t record) {
  if ((memory.mem_r32(record + 8u) >> 16u) != kFenceClut || (memory.mem_r32(record + 12u) >> 16u) != kFencePage) {
    return false;
  }
  const std::array<std::uint32_t, 4> uv{memory.mem_r32(record + 8u) & 0xFFFFu,
                                        memory.mem_r32(record + 12u) & 0xFFFFu,
                                        memory.mem_r32(record + 16u) & 0xFFFFu,
                                        memory.mem_r32(record + 16u) >> 16u};
  return std::ranges::all_of(uv, [](std::uint32_t corner) {
    const std::uint32_t u = corner & 0xFFu;
    const std::uint32_t v = corner >> 8u;
    return (u == kFenceU0 || u == kFenceU1) && (v == kFenceV0 || v == kFenceV1);
  });
}

const std::vector<FenceSlab::Edge> &FenceSlab::edges(Core &core, const Art &art) {
  const std::span<const std::uint16_t> vram = core.gpuDevice().vram().all();
  const std::size_t pageX = (static_cast<std::size_t>(art.page) & 0xFu) * 64u;
  const std::size_t pageY = ((static_cast<std::size_t>(art.page) >> 4u) & 1u) * 256u;
  const std::size_t clutX = (static_cast<std::size_t>(art.clut) & 0x3Fu) * 16u;
  const std::size_t clutY = static_cast<std::size_t>(art.clut >> 6u) & 0x1FFu;
  const int width = art.u1 - art.u0;
  const int height = art.v1 - art.v0;
  const std::size_t rowWords = static_cast<std::size_t>(width) / 4u + 2u;

  std::vector<std::uint16_t> texels;
  texels.reserve(16u + rowWords * static_cast<std::size_t>(height));
  texels.insert(texels.end(),
                vram.begin() + static_cast<std::ptrdiff_t>(clutY * kVramWidth + clutX),
                vram.begin() + static_cast<std::ptrdiff_t>(clutY * kVramWidth + clutX + 16u));
  for (int row = 0; row < height; ++row) {
    const std::size_t at = (pageY + art.v0 + static_cast<std::size_t>(row)) * kVramWidth + pageX + art.u0 / 4u;
    texels.insert(texels.end(),
                  vram.begin() + static_cast<std::ptrdiff_t>(at),
                  vram.begin() + static_cast<std::ptrdiff_t>(at + rowWords));
  }
  if (texels == texels_) {
    return edges_;
  }
  texels_ = std::move(texels);
  edges_.clear();

  const auto opaque = [&](int s, int t) {
    if (s < 0 || t < 0 || s >= width || t >= height) {
      return false;
    }
    const std::size_t u = art.u0 + static_cast<std::size_t>(s);
    const std::uint32_t word = vram[(pageY + art.v0 + static_cast<std::size_t>(t)) * kVramWidth + pageX + u / 4u];
    const std::uint32_t index = (word >> ((u % 4u) * 4u)) & 0xFu;
    return vram[clutY * kVramWidth + clutX + index] != 0u;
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
                        .uvFrom = {u8(art.u0 + column), u8(art.v0 + t)},
                        .uvTo = {u8(art.u0 + column), u8(art.v0 + end)}});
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
                        .uvFrom = {u8(art.u0 + s), u8(art.v0 + row)},
                        .uvTo = {u8(art.u0 + end), u8(art.v0 + row)}});
      s = end;
    }
  }
  return edges_;
}

std::uint32_t FenceSlab::draw(const psx::present::EmitMemory &memory, const Draw &draw) {
  Core &core = memory.core();
  psx::cpu::Gte &gte = core.gte();
  const Surface surface(memory, draw.record);
  const Vec viewer = eye(memory);
  Vec normal =
      normalised(cross(subtract(surface.corner(1), surface.corner(0)), subtract(surface.corner(2), surface.corner(0))));
  if (dot(normal, subtract(viewer, surface.corner(0))) < 0.0) {
    normal = scale(normal, -1.0);
  }
  const Vec rise = scale(normal, 0.5 * kThicknessTexels * surface.texel());

  // The record's own packet becomes the slab's near face.
  const Projected face = project(gte,
                                 {add(surface.corner(0), rise),
                                  add(surface.corner(1), rise),
                                  add(surface.corner(2), rise),
                                  add(surface.corner(3), rise)});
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
  const Art art{.clut = kFenceClut, .page = kFencePage, .u0 = kFenceU0, .v0 = kFenceV0, .u1 = kFenceU1, .v1 = kFenceV1};
  const Vec acrossS = normalised(subtract(surface.at(1.0, 0.0), surface.at(0.0, 0.0)));
  const Vec acrossT = normalised(subtract(surface.at(0.0, 1.0), surface.at(0.0, 0.0)));
  const OrderingTable table(memory, draw.ot);
  const PacketPool packets(memory);
  std::uint32_t pool = draw.end;
  for (const Edge &edge : edges(core, art)) {
    const Vec from = surface.at(edge.from[0], edge.from[1]);
    const Vec to = surface.at(edge.to[0], edge.to[1]);
    const Vec outward = add(scale(acrossS, edge.outward[0]), scale(acrossT, edge.outward[1]));
    if (dot(outward, subtract(viewer, lerp(from, to, 0.5))) <= 0.0) {
      continue;
    }
    const Projected wall = project(gte, {add(from, rise), add(to, rise), subtract(from, rise), subtract(to, rise)});
    if (!wall.valid) {
      continue;
    }
    const std::uint32_t uvFrom = edge.uvFrom[0] | (static_cast<std::uint32_t>(edge.uvFrom[1]) << 8u);
    const std::uint32_t uvTo = edge.uvTo[0] | (static_cast<std::uint32_t>(edge.uvTo[1]) << 8u);
    packets.reserve(pool, kQuadBytes);
    table.link({.packet = pool, .words = kQuadWords, .bucket = draw.bucket});
    memory.mem_w32(pool + 4u, (kGouraudTexturedQuad << 24u) | shaded);
    memory.storeVertex(pool + 8u, wall.vertices[0]);
    memory.mem_w32(pool + 12u, clut | uvFrom);
    memory.mem_w32(pool + 16u, shaded);
    memory.storeVertex(pool + 20u, wall.vertices[1]);
    memory.mem_w32(pool + 24u, page | uvTo);
    memory.mem_w32(pool + 28u, shaded);
    memory.storeVertex(pool + 32u, wall.vertices[2]);
    memory.mem_w32(pool + 36u, uvFrom);
    memory.mem_w32(pool + 40u, shaded);
    memory.storeVertex(pool + 44u, wall.vertices[3]);
    memory.mem_w32(pool + 48u, uvTo);
    pool += kQuadBytes;
  }
  return pool;
}

} // namespace tomba::render

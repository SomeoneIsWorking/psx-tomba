// game/render/gem_model.cpp — GemModel. See gem_model.h.
#include "gem_model.h"

#include "core.h"
#include "emit_memory.h"
#include "entry/session.h"
#include "gpu_device.h"
#include "guest_ordering_table.h"
#include "horizontal_visibility_cull.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

namespace tomba::render {
namespace {

constexpr std::uint32_t kCamera = 0x1F8000F8u; // Render_billboardCompose1's CAM2: the scene camera's matrix
constexpr std::uint32_t kClock = 0x1F80017Cu;  // RecordList_draw's turn clock
constexpr std::uint32_t kNodeX = 0x2Eu;        // the record's s16 position, high halves of node+0x2C/0x30/0x34
constexpr std::uint32_t kNodeY = 0x32u;
constexpr std::uint32_t kNodeZ = 0x36u;
constexpr std::uint32_t kNodeBias = 0x08u;   // s8 depth bias, as Render_billboardEmit adds it
constexpr std::uint32_t kNodeFrames = 0x38u; // the sprite animation's current frame entry
constexpr std::uint32_t kNodeParticles = 0x3Cu;
constexpr std::uint32_t kNodeClut = 0x5Cu;
constexpr std::uint32_t kNodeKind = 0x03u;
// BillboardKind_apply's 8-byte entries; +2 the CLUT it stores at node+0x5C.
constexpr std::uint32_t kKinds = 0x800A29CCu;
constexpr std::uint32_t kKindStride = 8u;
constexpr std::uint32_t kKindClut = 2u;
constexpr std::uint32_t kRtpt = 0x4A280030u;
constexpr std::uint32_t kFlatTriangle = 0x20u;
constexpr std::uint32_t kTriangleWords = 4u;
// Render_billboardEmit's corners are the particle's texels times this many view units.
constexpr double kTexelUnits = 5.0;
// The six frames of the cut show one fifth of a turn over the clock's 20 ticks.
constexpr double kTurnTicks = 20.0;
constexpr double kTurnPeriod = 2.0 * std::numbers::pi / 5.0;
// The art's cut fills this much of its square frame.
constexpr double kFill = 0.92;
// The highlight of the sprite art falls from the upper left, in front: view X right, Y down, Z away.
constexpr std::array<double, 3> kLight{-0.35, -0.7, -0.6};
constexpr double kAmbient = 0.15;

using Vec = GemModel::Vec;
using Mat = std::array<Vec, 3>;

} // namespace

GemModel::Cut GemModel::makeCut() {
  Cut cut;
  const double ringY = 1.0 / std::sqrt(5.0);
  const double ringR = 2.0 / std::sqrt(5.0);
  cut.vertices[0] = {0.0, -1.0, 0.0};
  for (std::size_t i = 0; i < 5; ++i) {
    const double upper = 2.0 * std::numbers::pi * static_cast<double>(i) / 5.0;
    const double lower = upper + std::numbers::pi / 5.0;
    cut.vertices[1 + i] = {ringR * std::cos(upper), -ringY, ringR * std::sin(upper)};
    cut.vertices[6 + i] = {ringR * std::cos(lower), ringY, ringR * std::sin(lower)};
  }
  cut.vertices[11] = {0.0, 1.0, 0.0};
  std::size_t f = 0;
  for (std::size_t i = 0; i < 5; ++i) {
    const auto u0 = static_cast<std::uint8_t>(1 + i);
    const auto u1 = static_cast<std::uint8_t>(1 + (i + 1) % 5);
    const auto l0 = static_cast<std::uint8_t>(6 + i);
    const auto l1 = static_cast<std::uint8_t>(6 + (i + 1) % 5);
    cut.faces[f++] = {{0, u1, u0}};
    cut.faces[f++] = {{u0, u1, l0}};
    cut.faces[f++] = {{l0, u1, l1}};
    cut.faces[f++] = {{11, l0, l1}};
  }
  return cut;
}

namespace {

Vec rotate(const Mat &m, const Vec &v) {
  return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2],
          m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
          m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
}

Mat multiply(const Mat &a, const Mat &b) {
  Mat out{};
  for (std::size_t r = 0; r < 3; ++r) {
    for (std::size_t c = 0; c < 3; ++c) {
      out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
    }
  }
  return out;
}

Vec subtract(const Vec &a, const Vec &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

Vec cross(const Vec &a, const Vec &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

double dot(const Vec &a, const Vec &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Vec normalised(const Vec &v) {
  const double length = std::sqrt(dot(v, v));
  return {v[0] / length, v[1] / length, v[2] / length};
}

std::uint32_t fixed(double v) {
  return static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(v * 4096.0)));
}

// The CLUT's colours as flat-polygon words, darkest first, its transparent entry left out.
std::vector<std::uint32_t> shades(Core &core, std::uint16_t clut) {
  // The CLUT row alone: a pending palette upload answers it without making the device draw.
  std::array<std::uint16_t, 16> row{};
  core.gpuDevice().vram().read({static_cast<int>(clut & 0x3Fu) * 16, static_cast<int>(clut >> 6u) & 0x1FF, 16, 1}, row);
  struct Shade {
    double luminance;
    std::uint32_t word;
  };
  std::vector<Shade> out;
  for (std::size_t i = 0; i < 16u; ++i) {
    const std::uint32_t colour = row.at(i);
    if ((colour & 0x7FFFu) == 0u) {
      continue;
    }
    const auto expand = [](std::uint32_t c5) {
      return (c5 << 3u) | (c5 >> 2u);
    };
    const std::uint32_t r = expand(colour & 31u);
    const std::uint32_t g = expand((colour >> 5u) & 31u);
    const std::uint32_t b = expand((colour >> 10u) & 31u);
    out.push_back({0.299 * r + 0.587 * g + 0.114 * b, r | (g << 8u) | (b << 16u)});
  }
  std::ranges::sort(out, [](const Shade &a, const Shade &b) {
    return a.luminance < b.luminance;
  });
  std::vector<std::uint32_t> words;
  words.reserve(out.size());
  for (const Shade &shade : out) {
    words.push_back(shade.word);
  }
  return words;
}

} // namespace

double GemModel::turnTicks(Core &core) {
  const std::uint16_t clock = core.mem_r16(kClock);
  const std::optional<float> t = sessionOf(&core).drawReplay.frame().replaying();
  if (!t) {
    clock_ = clock;
    return clock;
  }
  if (!clock_) {
    return clock;
  }
  const auto step = static_cast<std::uint16_t>(clock - *clock_);
  return static_cast<double>(*clock_) + static_cast<double>(step) * static_cast<double>(*t);
}

bool GemModel::isGem(Core &core, std::uint32_t node) {
  const std::uint8_t kind = core.mem_r8(node + kNodeKind);
  return draws(kind) && core.mem_r16(node + kNodeClut) == core.mem_r16(kKinds + (kind * kKindStride) + kKindClut);
}

void GemModel::draw(Core &core, std::uint32_t node) {
  const psx::present::EmitMemory memory(core);
  const std::uint32_t frames = core.mem_r32(node + kNodeFrames);
  if (frames == 0u) {
    return;
  }
  // The frame's first particle sizes and centres the cut as Render_billboardEmit places the sprite.
  const std::uint32_t particles = core.mem_r32(node + kNodeParticles);
  const std::uint32_t entry = particles + static_cast<std::uint32_t>(memory.mem_r16s(frames)) * 4u;
  if (memory.mem_r16s(entry) == 0) {
    return;
  }
  const std::uint32_t particle = particles + static_cast<std::uint32_t>(memory.mem_r16s(entry + 2u));
  const double width = core.mem_r8(particle + 0xAu);
  const double height = core.mem_r8(particle + 0xBu);
  const Vec offset{(memory.mem_r8s(particle + 0xEu) + width / 2.0) * kTexelUnits,
                   (memory.mem_r8s(particle + 0xFu) + height / 2.0) * kTexelUnits,
                   0.0};
  const double radius = 0.5 * std::min(width, height) * kTexelUnits * kFill;

  Mat camera{};
  for (std::size_t i = 0; i < 9; ++i) {
    camera[i / 3][i % 3] = memory.mem_r16s(kCamera + static_cast<std::uint32_t>(i * 2u)) / 4096.0;
  }
  const Vec world{static_cast<double>(memory.mem_r16s(node + kNodeX)),
                  static_cast<double>(memory.mem_r16s(node + kNodeY)),
                  static_cast<double>(memory.mem_r16s(node + kNodeZ))};
  Vec centre = rotate(camera, world);
  for (std::size_t i = 0; i < 3; ++i) {
    centre[i] += static_cast<double>(static_cast<std::int32_t>(core.mem_r32(kCamera + 0x14u + i * 4u))) + offset[i];
  }
  if (centre[2] <= radius) {
    return;
  }
  const double ticks = turnTicks(core);
  const double angle = ticks / kTurnTicks * kTurnPeriod;
  const Mat spin{{{std::cos(angle), 0.0, std::sin(angle)}, {0.0, 1.0, 0.0}, {-std::sin(angle), 0.0, std::cos(angle)}}};
  const Mat turn = multiply(camera, spin);

  psx::cpu::Gte &gte = core.gte();
  gte.writeControl(0, fixed(turn[0][0]) | (fixed(turn[0][1]) << 16u));
  gte.writeControl(1, fixed(turn[0][2]) | (fixed(turn[1][0]) << 16u));
  gte.writeControl(2, fixed(turn[1][1]) | (fixed(turn[1][2]) << 16u));
  gte.writeControl(3, fixed(turn[2][0]) | (fixed(turn[2][1]) << 16u));
  gte.writeControl(4, fixed(turn[2][2]));
  for (std::size_t i = 0; i < 3; ++i) {
    gte.writeControl(5 + static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(std::lround(centre[i])));
  }
  const auto bias = static_cast<std::int8_t>(core.mem_r8(node + kNodeBias));
  const psx::cpu::DepthUnit unit(gte, 1.0f, -4.0f * static_cast<float>(bias));
  std::array<psx::gte::ProjectedVertex, 12> projected{};
  for (std::size_t first = 0; first < projected.size(); first += 3) {
    for (std::size_t k = 0; k < 3; ++k) {
      const Vec &v = cut_.vertices[first + k];
      const auto component = [&](std::size_t axis) {
        return static_cast<std::uint32_t>(
            static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(v[axis] * radius))));
      };
      gte.writeData(static_cast<std::uint32_t>(k * 2), component(0) | (component(1) << 16u));
      gte.writeData(static_cast<std::uint32_t>(k * 2 + 1), component(2));
    }
    gte.execute(kRtpt);
    for (std::size_t k = 0; k < 3; ++k) {
      projected[first + k] = gte.projected(static_cast<std::uint32_t>(k));
    }
  }

  // Render_billboardEmit's whole-sprite tests: some corner over the draw window, some row above 240.
  std::array<std::uint32_t, 12> xs{};
  bool onY = false;
  for (std::size_t i = 0; i < projected.size(); ++i) {
    xs[i] = projected[i].word() & 0xFFFFu;
    onY = onY || (projected[i].word() >> 16u) < 240u;
  }
  if (!onY || !tomba::horizontal_cull::forDrawWindow(&core).keepsX(
                  xs.data(), static_cast<int>(xs.size()), psx::present::CornerDomain::Packed16)) {
    return;
  }
  const std::int32_t bucket =
      OrderingTable::compressDepth(static_cast<std::int32_t>(centre[2]) / 4 + static_cast<std::int32_t>(bias));
  if (!OrderingTable::inDepthRange(bucket)) {
    return;
  }

  const std::vector<std::uint32_t> ramp = shades(core, core.mem_r16(node + kNodeClut));
  if (ramp.empty()) {
    return;
  }
  const Vec light = normalised(kLight);
  const OrderingTable table = OrderingTable::active(memory);
  const PacketPool packets(memory);
  for (const Face &face : cut_.faces) {
    const Vec a = rotate(turn, cut_.vertices[face.v[0]]);
    const Vec b = rotate(turn, cut_.vertices[face.v[1]]);
    const Vec c = rotate(turn, cut_.vertices[face.v[2]]);
    const Vec outward{(a[0] + b[0] + c[0]) / 3.0, (a[1] + b[1] + c[1]) / 3.0, (a[2] + b[2] + c[2]) / 3.0};
    Vec normal = normalised(cross(subtract(b, a), subtract(c, a)));
    if (dot(normal, outward) < 0.0) {
      normal = {-normal[0], -normal[1], -normal[2]};
    }
    const Vec middle{centre[0] + radius * outward[0], centre[1] + radius * outward[1], centre[2] + radius * outward[2]};
    if (dot(normal, middle) >= 0.0) {
      continue;
    }
    const double shade = kAmbient + (1.0 - kAmbient) * std::max(0.0, dot(normal, light));
    const auto index = std::min(ramp.size() - 1u, static_cast<std::size_t>(shade * static_cast<double>(ramp.size())));
    const std::uint32_t packet = packets.reserve((kTriangleWords + 1u) * 4u);
    table.link({.packet = packet, .words = kTriangleWords, .bucket = static_cast<std::uint32_t>(bucket)});
    core.mem_w32(packet + 4u, (kFlatTriangle << 24u) | ramp[index]);
    for (std::size_t k = 0; k < 3; ++k) {
      memory.storeVertex(packet + 8u + static_cast<std::uint32_t>(k * 4u), projected[face.v[k]]);
    }
    packets.setCursor(packet + (kTriangleWords + 1u) * 4u);
  }
}

} // namespace tomba::render

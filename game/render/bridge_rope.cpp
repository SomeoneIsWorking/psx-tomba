// game/render/bridge_rope.cpp — FUN_80134064 (A00). See bridge_rope.h; tomba2-decomp
// docs/notes/sector-visibility-gates.md (FUN_801341E8) for where each rope runs.
#include "bridge_rope.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "horizontal_visibility_cull.h"
#include "list_job.h"
#include "math/vec3.h"
#include "quad_rtpt_submit.h"
#include "world/ground_map.h"
#include "world/ground_surface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace tomba::render {

namespace {

using math::Vec3;

// The guest's frame: its POLY_FT4 template and the four corners it submits.
constexpr std::uint32_t kFrameBytes = 0x70u;
constexpr std::uint32_t kTemplate = 0x10u;
constexpr std::uint32_t kCorners = 0x38u;
constexpr std::int16_t kSegment = 0x78;
constexpr std::uint32_t kBucketBias = static_cast<std::uint32_t>(-8); // the rope's; the stake sorts at its own depth

// The rope's art on the bridge node.
constexpr std::uint32_t kPage = 0x60u;
constexpr std::uint32_t kClut = 0x62u;
constexpr std::uint32_t kUv = 0x64u; // four halves, u | v << 8, corner order
constexpr std::uint32_t kWidth = 0x6Cu;

constexpr std::uint8_t kRawQuad = 0x2D;
constexpr std::uint8_t kShadedQuad = 0x2C;
constexpr std::uint8_t kNeutral = 0x80;

// The deck end and the anchor end FUN_801341E8 leaves for the rope (x is the deck's for both), and the world view it
// composed the rope's rotation with.
constexpr std::uint32_t kDeck = 0x1F8000C0u;
constexpr std::uint32_t kAnchor = 0x1F8000C8u;
constexpr std::uint32_t kView = 0x1F8000F8u;

constexpr int kSides = 8;
constexpr double kEdgeShade = 0.45;
constexpr double kCapShade = 0.85;
// The stake behind each anchor, in world units: set back from the anchor away from the deck to the first place whose
// ground is drawn at its centre and all round it within kFlat, its foot sunk under the lowest of those.
constexpr std::int32_t kSetBackFirst = 40;
constexpr std::int32_t kSetBackLast = 160;
constexpr std::int32_t kSetBackStep = 20;
constexpr std::int32_t kStakeRadius = 12;
constexpr std::int32_t kFlat = 12;
constexpr std::int32_t kSink = 6;
constexpr double kStakeHeight = 110.0;
constexpr double kTieBelowTop = 24.0; // the highest the rope ties on
constexpr double kTieAboveFoot = 30.0;
constexpr double kBandLength = 36.0; // the rope's turns round the stake
constexpr double kBandRadius = 1.3;  // in stake radii
// The stake is a plain stretch of one rail of A00's pole ladder art (LadderModel's, page 0xB, CLUT 0x3EF3), above its
// first lashing.
constexpr std::uint16_t kStakePage = 0x0B;
constexpr std::uint16_t kPageBits = 0x1F;
constexpr std::uint16_t kStakeClut = 0x3EF3;
constexpr std::array<std::uint16_t, 4> kStakeUv{204u | 162u << 8, 209u | 162u << 8, 204u | 174u << 8, 209u | 174u << 8};
struct Art {
  std::uint16_t page = 0;
  std::uint16_t clut = 0;
  std::array<std::uint16_t, 4> uv{}; // u | v << 8, corner order

  // The texel at (s, t) across the four corners.
  [[nodiscard]] std::uint16_t texel(double s, double t) const {
    const auto at = [&](int shift) {
      const auto c = [&](std::size_t i) {
        return static_cast<double>((uv[i] >> shift) & 0xFFu);
      };
      const double top = c(0) + (c(1) - c(0)) * s;
      const double bottom = c(2) + (c(3) - c(2)) * s;
      return static_cast<std::uint16_t>(std::clamp(std::lround(top + (bottom - top) * t), 0L, 255L));
    };
    return static_cast<std::uint16_t>(at(0) | (at(8) << 8));
  }
};

struct Rope {
  const psx::present::EmitMemory &memory;
  std::uint32_t frame;
  std::uint32_t ot;
  psx::present::ScreenCull visible;
  Art art;
  Vec3 eye; // in the rope's frame
  std::uint32_t bias = kBucketBias;

  [[nodiscard]] std::uint32_t templateAt() const {
    return frame + kTemplate;
  }
  [[nodiscard]] std::uint32_t cornersAt() const {
    return frame + kCorners;
  }

  void corner(std::uint32_t i, std::int16_t x, std::int16_t y, std::int16_t z) const {
    const std::uint32_t at = cornersAt() + i * 8u;
    memory.mem_w16(at, static_cast<std::uint16_t>(x));
    memory.mem_w16(at + 2u, static_cast<std::uint16_t>(y));
    memory.mem_w16(at + 4u, static_cast<std::uint16_t>(z));
  }
  void corner(std::uint32_t i, const Vec3 &p) const {
    corner(i,
           static_cast<std::int16_t>(std::lround(p[0])),
           static_cast<std::int16_t>(std::lround(p[1])),
           static_cast<std::int16_t>(std::lround(p[2])));
  }

  void submit(const QuadRtptSubmit::Layout &layout) const {
    QuadRtptSubmit::submit(
        memory, {.list = templateAt(), .ot = ot, .count = bias, .sp = frame, .a1 = cornersAt()}, visible, layout);
  }

  // One shaded textured quad, its corners in the guest's Z order with their (s, t) on `art`.
  void quad(const Art &art,
            const std::array<Vec3, 4> &at,
            const std::array<std::array<double, 2>, 4> &st,
            double shade) const {
    const std::uint32_t tmpl = templateAt();
    for (std::uint32_t i = 0; i < 4u; ++i) {
      corner(i, at[i]);
    }
    const auto lit = static_cast<std::uint8_t>(std::lround(kNeutral * shade));
    for (std::uint32_t k = 0; k < 3u; ++k) {
      memory.mem_w8(tmpl + 4u + k, lit);
    }
    memory.mem_w8(tmpl + 7u, kShadedQuad);
    memory.mem_w16(tmpl + 0x0Cu, art.texel(st[0][0], st[0][1]));
    memory.mem_w16(tmpl + 0x0Eu, art.clut);
    memory.mem_w16(tmpl + 0x14u, art.texel(st[1][0], st[1][1]));
    memory.mem_w16(tmpl + 0x16u, art.page);
    memory.mem_w16(tmpl + 0x1Cu, art.texel(st[2][0], st[2][1]));
    memory.mem_w16(tmpl + 0x24u, art.texel(st[3][0], st[3][1]));
    submit(QuadRtptSubmit::kFt4);
  }

  // A round bar of `art` from `base` along unit `axis` for `length`, the art wrapped across the half facing the eye
  // and repeated every guest segment, `t0`..`t1` of its height per segment; `capped` closes its far end.
  void tube(const Art &art,
            const Vec3 &base,
            const Vec3 &axis,
            double length,
            double radius,
            double t0,
            double t1,
            bool capped = false) const {
    Vec3 toward = math::subtract(eye, base);
    toward = math::subtract(toward, math::scale(axis, math::dot(toward, axis)));
    if (math::length(toward) < 1e-6) {
      return;
    }
    const Vec3 front = math::normalised(toward);
    const Vec3 side = math::cross(front, axis);
    const auto around = [&](double a) {
      return math::add(math::scale(front, radius * std::cos(a)), math::scale(side, radius * std::sin(a)));
    };
    const auto edge = [](int j) {
      return -std::numbers::pi + 2.0 * std::numbers::pi * j / kSides;
    };
    for (double from = 0.0; from < length; from += kSegment) {
      const double to = std::min(length, from + kSegment);
      const Vec3 near = math::add(base, math::scale(axis, from));
      const Vec3 far = math::add(base, math::scale(axis, to));
      for (int j = 0; j < kSides; ++j) {
        const double a0 = edge(j);
        const double a1 = edge(j + 1);
        if (std::cos(a0) <= 0.0 && std::cos(a1) <= 0.0) {
          continue;
        }
        const double s0 = 0.5 + 0.5 * std::sin(a0);
        const double s1 = 0.5 + 0.5 * std::sin(a1);
        quad(art,
             {math::add(near, around(a0)),
              math::add(near, around(a1)),
              math::add(far, around(a0)),
              math::add(far, around(a1))},
             {{{s0, t0}, {s1, t0}, {s0, t1}, {s1, t1}}},
             kEdgeShade + (1.0 - kEdgeShade) * std::max(0.0, std::cos((a0 + a1) / 2.0)));
      }
    }
    const Vec3 end = math::add(base, math::scale(axis, length));
    if (!capped || math::dot(math::subtract(eye, end), axis) <= 0.0) {
      return;
    }
    // A fan of quads from the centre, two sides each.
    const auto st = [](double a) {
      return std::array<double, 2>{0.5 + 0.5 * std::sin(a), 0.5 + 0.5 * std::cos(a)};
    };
    for (int j = 0; j < kSides; j += 2) {
      quad(art,
           {end,
            math::add(end, around(edge(j))),
            math::add(end, around(edge(j + 2))),
            math::add(end, around(edge(j + 1)))},
           {{{0.5, 0.5}, st(edge(j)), st(edge(j + 2)), st(edge(j + 1))}},
           kCapShade);
    }
  }
};

Vec3 worldAt(const psx::present::EmitMemory &memory, std::uint32_t at, std::int32_t x) {
  return {static_cast<double>(x),
          static_cast<double>(memory.mem_r16s(at + 2u)),
          static_cast<double>(memory.mem_r16s(at + 4u))};
}

// The guest's strip: segments of kSegment with the whole art each, then the remainder.
void strip(const Rope &rope, std::int16_t half, std::int16_t length) {
  const std::uint32_t tmpl = rope.templateAt();
  for (std::uint32_t k = 0; k < 3u; ++k) {
    rope.memory.mem_w8(tmpl + 4u + k, kNeutral);
  }
  rope.memory.mem_w8(tmpl + 7u, kRawQuad);
  rope.memory.mem_w16(tmpl + 0x16u, rope.art.page);
  rope.memory.mem_w16(tmpl + 0x0Eu, rope.art.clut);
  rope.memory.mem_w16(tmpl + 0x0Cu, rope.art.uv[0]);
  rope.memory.mem_w16(tmpl + 0x14u, rope.art.uv[1]);
  rope.memory.mem_w16(tmpl + 0x1Cu, rope.art.uv[2]);
  rope.memory.mem_w16(tmpl + 0x24u, rope.art.uv[3]);
  const auto negative = static_cast<std::int16_t>(-half);
  std::int16_t y = 0;
  const auto place = [&](std::int16_t far) {
    rope.corner(0, negative, y, 0);
    rope.corner(1, half, y, 0);
    rope.corner(2, negative, far, 0);
    rope.corner(3, half, far, 0);
  };
  for (int i = 0; i < length / kSegment; ++i) {
    place(static_cast<std::int16_t>(y - kSegment));
    rope.submit(QuadRtptSubmit::kFt4);
    y = static_cast<std::int16_t>(y - kSegment);
  }
  place(static_cast<std::int16_t>(y - length % kSegment));
  rope.submit(QuadRtptSubmit::kFt4);
}

} // namespace

std::optional<BridgeRope::Stake> BridgeRope::stakeFor(Core &core, const std::array<std::int32_t, 4> &ends) {
  const std::uint32_t map = core.mem_r32(GroundMap::kPointer);
  for (const Tie &tie : ties_) {
    if (tie.map == map && tie.ends == ends) {
      return tie.stake;
    }
  }
  const double awayX = ends[2] - ends[0];
  const double awayZ = ends[3] - ends[1];
  const double reach = std::hypot(awayX, awayZ);
  const GroundSurface ground(core);
  std::optional<Stake> found;
  for (std::int32_t back = kSetBackFirst; reach > 0.0 && !found && back <= kSetBackLast; back += kSetBackStep) {
    const auto x = static_cast<std::int32_t>(std::lround(ends[2] + awayX / reach * back));
    const auto z = static_cast<std::int32_t>(std::lround(ends[3] + awayZ / reach * back));
    std::optional<std::int32_t> highest;
    std::optional<std::int32_t> lowest;
    for (const auto [dx, dz] : std::array<std::array<std::int32_t, 2>, 5>{
             {{0, 0}, {kStakeRadius, 0}, {-kStakeRadius, 0}, {0, kStakeRadius}, {0, -kStakeRadius}}}) {
      const std::optional<std::int32_t> top = ground.top(x + dx, z + dz);
      if (!top) {
        lowest.reset();
        break;
      }
      highest = std::min(highest.value_or(*top), *top);
      lowest = std::max(lowest.value_or(*top), *top);
    }
    if (lowest && *lowest - *highest <= kFlat) {
      found = Stake{.x = x, .z = z, .foot = *lowest + kSink};
    }
  }
  ties_.push_back({.map = map, .ends = ends, .stake = found});
  return found;
}

void BridgeRope::draw(Core *core) {
  const psx::present::EmitMemory memory(*core);
  const std::uint32_t node = core->r[4];
  const auto length = static_cast<std::int16_t>(core->r[5]);
  Rope rope{.memory = memory,
            .frame = core->r[29] - kFrameBytes,
            .ot = memory.mem_r32(OrderingTable::kBasePointer),
            .visible = horizontal_cull::forDrawWindow(core),
            .art = {.page = memory.mem_r16(node + kPage), .clut = memory.mem_r16(node + kClut)},
            .eye = {}};
  for (std::uint32_t i = 0; i < 4u; ++i) {
    rope.art.uv[i] = memory.mem_r16(node + kUv + i * 2u);
  }
  const auto half = static_cast<std::int16_t>(memory.mem_r16s(node + kWidth) / 2);
  if (!ModSettings::solidObjects()) {
    strip(rope, half, length);
    return;
  }

  // The rope's frame: the GTE holds view * rope rotation and the deck end in view space.
  psx::cpu::Gte &gte = core->gte();
  std::array<Vec3, 3> rotation{};
  for (std::uint32_t i = 0; i < 9u; ++i) {
    const std::uint32_t word = gte.readControl(psx::gte::kRotation + i / 2u);
    const auto value = static_cast<std::int16_t>(i % 2u == 0u ? word & 0xFFFFu : word >> 16u);
    rotation[i / 3u][i % 3u] = value / 4096.0;
  }
  Vec3 translation{};
  for (std::uint32_t i = 0; i < 3u; ++i) {
    translation[i] = static_cast<std::int32_t>(gte.readControl(psx::gte::kTranslationX + i));
  }
  const auto toRope = [&](const Vec3 &v) {
    return Vec3{rotation[0][0] * v[0] + rotation[1][0] * v[1] + rotation[2][0] * v[2],
                rotation[0][1] * v[0] + rotation[1][1] * v[1] + rotation[2][1] * v[2],
                rotation[0][2] * v[0] + rotation[1][2] * v[1] + rotation[2][2] * v[2]};
  };
  rope.eye = math::scale(toRope(translation), -1.0);
  const double radius = std::abs(half);

  // World offsets into the rope's frame, through the view: rope = (view * rotation)^T * view * world.
  std::array<double, 9> view{};
  for (std::uint32_t i = 0; i < 9u; ++i) {
    view[i] = memory.mem_r16s(kView + i * 2u) / 4096.0;
  }
  const auto ropeOffset = [&](const Vec3 &w) {
    return toRope({view[0] * w[0] + view[1] * w[1] + view[2] * w[2],
                   view[3] * w[0] + view[4] * w[1] + view[5] * w[2],
                   view[6] * w[0] + view[7] * w[1] + view[8] * w[2]});
  };
  const auto deckX = static_cast<std::int32_t>(memory.mem_r16s(kDeck));
  const Vec3 deck = worldAt(memory, kDeck, deckX);
  const Vec3 anchor = worldAt(memory, kAnchor, deckX);
  const std::optional<Stake> stake =
      stakeFor(*core, {deckX, memory.mem_r16s(kDeck + 4u), deckX, memory.mem_r16s(kAnchor + 4u)});
  if (!stake) {
    rope.tube(rope.art, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius, 0.0, 1.0);
    return;
  }
  const double stakeX = stake->x;
  const double stakeZ = stake->z;
  const double footY = stake->foot;
  const double tieY = std::clamp(anchor[1], footY - kStakeHeight + kTieBelowTop, footY - kTieAboveFoot);
  const Vec3 tie = ropeOffset({stakeX - deck[0], tieY - deck[1], stakeZ - deck[2]});
  // The guest's stretch to its anchor keeps the guest's bias; the stretch on to the tie sorts at its own depth.
  const Vec3 toTie = math::normalised(tie);
  const double reach = std::min<double>(length, math::length(tie));
  rope.tube(rope.art, {0.0, 0.0, 0.0}, toTie, reach, radius, 0.0, 1.0);
  rope.bias = 0;
  rope.tube(rope.art, math::scale(toTie, reach), toTie, math::length(tie) - reach, radius, 0.0, 1.0);

  const Vec3 up = math::normalised(ropeOffset({0.0, -1.0, 0.0}));
  const Vec3 base = ropeOffset({stakeX - deck[0], footY - deck[1], stakeZ - deck[2]});
  const Art stakeArt{.page = static_cast<std::uint16_t>((rope.art.page & ~kPageBits) | kStakePage),
                     .clut = kStakeClut,
                     .uv = kStakeUv};
  rope.tube(stakeArt, base, up, kStakeHeight, kStakeRadius, 0.0, 1.0, true);
  rope.tube(rope.art,
            math::subtract(tie, math::scale(up, kBandLength / 2.0)),
            up,
            kBandLength,
            kStakeRadius * kBandRadius,
            0.0,
            0.35);
}

void BridgeRope::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A00", kDraw, "BridgeRope::draw", [](Core *core) {
    sessionOf(core).bridgeRope.draw(core);
  });
}

} // namespace tomba::render

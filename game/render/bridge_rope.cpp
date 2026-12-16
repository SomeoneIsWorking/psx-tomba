// game/render/bridge_rope.cpp — FUN_80134064 (A00). See bridge_rope.h; tomba2-decomp
// docs/notes/sector-visibility-gates.md (FUN_801341E8) for where each rope runs.
#include "bridge_rope.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "depth_test.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "guest_ordering_table.h"
#include "horizontal_visibility_cull.h"
#include "list_job.h"
#include "math/vec3.h"
#include "quad_rtpt_submit.h"
#include "round_bar.h"
#include "world/ground_map.h"
#include "world/ground_surface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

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

// The deck end and the anchor end FUN_801341E8 leaves for the rope (x is the deck's for both), and the world view it
// composed the rope's rotation with.
constexpr std::uint32_t kDeck = 0x1F8000C0u;
constexpr std::uint32_t kAnchor = 0x1F8000C8u;
constexpr std::uint32_t kView = 0x1F8000F8u;

// The pulley post behind each anchor, in world units: set back from the anchor away from the deck to the first place
// whose ground is drawn at its centre, all round it and under its counterweight within kFlat, its foot sunk under the
// lowest of those.
constexpr std::int32_t kSetBackFirst = 40;
constexpr std::int32_t kSetBackLast = 160;
constexpr std::int32_t kSetBackStep = 20;
constexpr std::int32_t kStakeRadius = 12;
constexpr std::int32_t kFlat = 12;
constexpr std::int32_t kSink = 6;
// The post, and the pulley on a fork on top of it, turning in the rope's upright plane; the rope runs over the wheel's
// top, sunk in its groove, and down its back to a counterweight hanging kWeightClear above the ground.
constexpr double kPostHeight = 70.0;
constexpr int kWheelSides = 16;
constexpr double kForkGap = 2.0; // between the post's top and the wheel's bottom, and the wheel and each prong
constexpr double kProngRadius = 2.5;
constexpr double kAxleRadius = 3.0;
constexpr double kArcStep = std::numbers::pi / 12.0;
constexpr double kWeightClear = 30.0;

// The pulley's sizes, in rope radii where they follow the rope.
struct Pulley {
  static constexpr double kWheel = 3.0;
  static constexpr double kSunk = 0.3;   // of the rope in the groove
  static constexpr double kFlange = 4.0; // world units either side of the rope
  static constexpr double kWeight = 1.6;
  static constexpr double kWeightLength = 2.5; // in weight radii

  double wheel = 0.0;
  double seat = 0.0; // the rope's centre line round the hub, and its fall behind the post
  double width = 0.0;
  double weight = 0.0;
  double weightLength = 0.0;

  static Pulley of(double rope) {
    const double wheel = kWheel * rope;
    return {.wheel = wheel,
            .seat = wheel + (1.0 - kSunk) * rope,
            .width = 2.0 * (rope + kFlange),
            .weight = kWeight * rope,
            .weightLength = kWeightLength * kWeight * rope};
  }
};
// The post, fork, wheel and weight are a plain stretch of one rail of A00's pole ladder art (LadderModel's, page 0xB,
// CLUT 0x3EF3), above its first lashing.
constexpr std::uint16_t kStakePage = 0x0B;
constexpr std::uint16_t kPageBits = 0x1F;
constexpr std::uint16_t kStakeClut = 0x3EF3;
constexpr std::array<std::uint16_t, 4> kStakeUv{204u | 162u << 8, 209u | 162u << 8, 204u | 174u << 8, 209u | 174u << 8};
Vec3 worldAt(const psx::present::EmitMemory &memory, std::uint32_t at, std::int32_t x) {
  return {static_cast<double>(x),
          static_cast<double>(memory.mem_r16s(at + 2u)),
          static_cast<double>(memory.mem_r16s(at + 4u))};
}

// The guest's strip: segments of kSegment with the whole art each, then the remainder.
void strip(const RoundBars &bars, const BarArt &art, std::int16_t half, std::int16_t length) {
  const psx::present::EmitMemory &memory = bars.memory();
  const std::uint32_t tmpl = bars.place().templateAt;
  for (std::uint32_t k = 0; k < 3u; ++k) {
    memory.mem_w8(tmpl + 4u + k, RoundBars::kNeutral);
  }
  memory.mem_w8(tmpl + 7u, kRawQuad);
  memory.mem_w16(tmpl + 0x16u, art.page);
  memory.mem_w16(tmpl + 0x0Eu, art.clut);
  memory.mem_w16(tmpl + 0x0Cu, art.uv[0]);
  memory.mem_w16(tmpl + 0x14u, art.uv[1]);
  memory.mem_w16(tmpl + 0x1Cu, art.uv[2]);
  memory.mem_w16(tmpl + 0x24u, art.uv[3]);
  double y = 0.0;
  const auto place = [&](double far) {
    bars.corner(0, {static_cast<double>(-half), y, 0.0});
    bars.corner(1, {static_cast<double>(half), y, 0.0});
    bars.corner(2, {static_cast<double>(-half), far, 0.0});
    bars.corner(3, {static_cast<double>(half), far, 0.0});
  };
  for (int i = 0; i < length / kSegment; ++i) {
    place(y - kSegment);
    bars.submit();
    y -= kSegment;
  }
  place(y - length % kSegment);
  bars.submit();
}

} // namespace

std::optional<BridgeRope::Stake>
BridgeRope::stakeFor(Core &core, const std::array<std::int32_t, 4> &ends, double dropBehind, double weightRadius) {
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
    const auto behind = [&](double by) {
      return std::array<std::int32_t, 2>{static_cast<std::int32_t>(std::lround(awayX / reach * by)),
                                         static_cast<std::int32_t>(std::lround(awayZ / reach * by))};
    };
    for (const auto [dx, dz] : std::array<std::array<std::int32_t, 2>, 8>{{{0, 0},
                                                                           {kStakeRadius, 0},
                                                                           {-kStakeRadius, 0},
                                                                           {0, kStakeRadius},
                                                                           {0, -kStakeRadius},
                                                                           behind(dropBehind - weightRadius),
                                                                           behind(dropBehind),
                                                                           behind(dropBehind + weightRadius)}}) {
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
  const std::uint32_t frame = core->r[29] - kFrameBytes;
  const RoundBars::Place place{.templateAt = frame + kTemplate,
                               .cornersAt = frame + kCorners,
                               .sp = frame,
                               .ot = memory.mem_r32(OrderingTable::kBasePointer)};
  const psx::present::ScreenCull visible = horizontal_cull::forDrawWindow(core);
  BarArt art{.page = memory.mem_r16(node + kPage), .clut = memory.mem_r16(node + kClut)};
  for (std::uint32_t i = 0; i < 4u; ++i) {
    art.uv[i] = memory.mem_r16(node + kUv + i * 2u);
  }
  const auto half = static_cast<std::int16_t>(memory.mem_r16s(node + kWidth) / 2);
  if (!ModSettings::solidObjects()) {
    strip(RoundBars(memory, place, visible, {}), art, half, length);
    return;
  }

  // The rope's frame: the GTE holds view * rope rotation and the deck end in view space.
  const GteFrame ropeFrame = GteFrame::read(core->gte());
  RoundBars rope(memory, place, visible, ropeFrame.eye(), kSite);
  rope.bias = kBucketBias;
  const double radius = std::abs(half);
  const BarSpan wrapped{.repeat = kSegment};

  // World offsets into the rope's frame, through the view: rope = (view * rotation)^T * view * world.
  std::array<double, 9> view{};
  for (std::uint32_t i = 0; i < 9u; ++i) {
    view[i] = memory.mem_r16s(kView + i * 2u) / 4096.0;
  }
  const auto ropeOffset = [&](const Vec3 &w) {
    return ropeFrame.toLocal({view[0] * w[0] + view[1] * w[1] + view[2] * w[2],
                              view[3] * w[0] + view[4] * w[1] + view[5] * w[2],
                              view[6] * w[0] + view[7] * w[1] + view[8] * w[2]});
  };
  const auto deckX = static_cast<std::int32_t>(memory.mem_r16s(kDeck));
  const Vec3 deck = worldAt(memory, kDeck, deckX);
  const Pulley pulley = Pulley::of(radius);
  const std::optional<Stake> stake = stakeFor(
      *core, {deckX, memory.mem_r16s(kDeck + 4u), deckX, memory.mem_r16s(kAnchor + 4u)}, pulley.seat, pulley.weight);
  if (!stake) {
    rope.tube(art, wrapped, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius);
    rope.flush();
    return;
  }
  // In the rope's frame: a world point, and a world direction.
  const auto local = [&](const Vec3 &w) {
    return ropeOffset(math::subtract(w, deck));
  };
  const Vec3 foot{static_cast<double>(stake->x), static_cast<double>(stake->foot), static_cast<double>(stake->z)};
  const Vec3 up{0.0, -1.0, 0.0};
  const Vec3 away = math::normalised({foot[0] - deck[0], 0.0, foot[2] - deck[2]});
  const Vec3 axle = math::normalised(math::cross(away, up));
  const Vec3 postTop = math::add(foot, math::scale(up, kPostHeight));
  const Vec3 hub = math::add(postTop, math::scale(up, kForkGap + pulley.wheel));
  // The wheel's plane: h along `away`, v up, about the hub.
  const auto onWheel = [&](double h, double v) {
    return math::add(hub, math::add(math::scale(away, h), math::scale(up, v)));
  };

  // The rope meets the wheel where it runs tangent to its seat, over the top from the deck's side.
  const double seat = pulley.seat;
  const double deckH = math::dot(math::subtract(deck, hub), away);
  const double deckV = math::dot(math::subtract(deck, hub), up);
  const double deckReach = std::hypot(deckH, deckV);
  if (deckReach <= seat) {
    rope.tube(art, wrapped, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius);
    rope.flush();
    return;
  }
  const double toDeck = std::atan2(deckV, deckH);
  const double spread = std::acos(seat / deckReach);
  const double upper = std::sin(toDeck - spread) > std::sin(toDeck + spread) ? toDeck - spread : toDeck + spread;
  // The arc runs from there back over the top to the wheel's back (angle 0), so the contact is taken in (-pi, pi].
  const double meet = std::atan2(std::sin(upper), std::cos(upper));
  std::vector<Vec3> line;
  const int arcs = std::max(1, static_cast<int>(std::ceil(std::abs(meet) / kArcStep)));
  for (int k = 0; k <= arcs; ++k) {
    const double a = meet * (1.0 - static_cast<double>(k) / arcs);
    line.push_back(local(onWheel(seat * std::cos(a), seat * std::sin(a))));
  }
  const double weightTop = stake->foot - kWeightClear - pulley.weightLength;
  line.push_back(local(onWheel(seat, hub[1] - weightTop)));

  // The guest's stretch to its anchor keeps the guest's bias; the rest sorts at its own depth.
  const Vec3 toMeet = math::normalised(line.front());
  const double reach = std::min<double>(length, math::length(line.front()));
  rope.tube(art, wrapped, {0.0, 0.0, 0.0}, toMeet, reach, radius);
  rope.bias = 0;
  line.insert(line.begin(), math::scale(toMeet, reach));
  rope.path(art, wrapped, line, radius);

  const BarArt wood{
      .page = static_cast<std::uint16_t>((art.page & ~kPageBits) | kStakePage), .clut = kStakeClut, .uv = kStakeUv};
  const Vec3 upLocal = math::normalised(ropeOffset(up));
  const Vec3 axleLocal = math::normalised(ropeOffset(axle));
  // The axle's end toward the eye, so the wheel's and the axle's caps face it.
  const Vec3 hubLocal = local(hub);
  const Vec3 outward =
      math::dot(math::subtract(ropeFrame.eye(), hubLocal), axleLocal) >= 0.0 ? axleLocal : math::scale(axleLocal, -1.0);
  rope.tube(wood, wrapped, local(foot), upLocal, kPostHeight, kStakeRadius, true);
  const double prongOut = pulley.width / 2.0 + kForkGap + kProngRadius;
  for (const double side : {-1.0, 1.0}) {
    rope.tube(wood,
              wrapped,
              math::add(local(postTop), math::scale(axleLocal, side * prongOut)),
              upLocal,
              kForkGap + pulley.wheel + kAxleRadius,
              kProngRadius,
              true);
  }
  const double axleHalf = prongOut + kProngRadius + kForkGap;
  rope.tube(wood,
            wrapped,
            math::subtract(hubLocal, math::scale(outward, axleHalf)),
            outward,
            2.0 * axleHalf,
            kAxleRadius,
            true);
  rope.sides = kWheelSides;
  rope.tube(wood,
            wrapped,
            math::subtract(hubLocal, math::scale(outward, pulley.width / 2.0)),
            outward,
            pulley.width,
            pulley.wheel,
            true);
  rope.sides = RoundSides::kDefault;
  rope.tube(wood,
            wrapped,
            local(onWheel(seat, hub[1] - stake->foot + kWeightClear)),
            upLocal,
            pulley.weightLength,
            pulley.weight,
            true);
  rope.flush();
}

void BridgeRope::markDepth(Core &core) {
  core.depthTest.mark(kSite, psx::present::DepthOrder::Polygon);
}

void BridgeRope::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A00", kDraw, "BridgeRope::draw", [](Core *core) {
    sessionOf(core).bridgeRope.draw(core);
  });
}

} // namespace tomba::render

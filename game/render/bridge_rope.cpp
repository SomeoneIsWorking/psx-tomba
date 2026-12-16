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

// The pulley at the rope's deck end: the deck's rope ends at the wheel's hub, which turns in the rope's upright
// plane on an iron bracket whose arms run level toward the anchor into the cliff, kBite past where the drawn ground
// first rises to the hub's height (within kFaceSearch world units).
constexpr double kFaceStep = 4.0;
constexpr double kFaceSearch = 400.0;
constexpr double kFaceGap = 3.0; // between the wheel and each arm
constexpr double kBite = 8.0;
constexpr int kWheelSides = 16;

// The pulley's sizes from the rope's radius.
struct Pulley {
  static constexpr double kWheel = 2.0;      // in rope radii
  static constexpr double kFlange = 4.0;     // world units: each flange's width, beside the rope
  static constexpr double kFlangeRise = 0.6; // in rope radii past the groove
  static constexpr double kAxle = 0.22;      // in wheel radii
  static constexpr double kArm = 0.14;       // in wheel radii

  double wheel = 0.0; // the groove's floor
  double width = 0.0; // between the flanges' outer faces
  double flange = 0.0;
  double axle = 0.0;
  double arm = 0.0;

  static Pulley of(double rope) {
    const double wheel = kWheel * rope;
    return {.wheel = wheel,
            .width = 2.0 * (rope + kFlange),
            .flange = wheel + kFlangeRise * rope,
            .axle = kAxle * wheel,
            .arm = kArm * wheel};
  }
};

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

std::optional<BridgeRope::Mount> BridgeRope::mountFor(Core &core, const std::array<std::int32_t, 4> &ends) {
  const std::uint32_t map = core.mem_r32(GroundMap::kPointer);
  for (const Tie &tie : ties_) {
    if (tie.map == map && tie.ends == ends) {
      return tie.mount;
    }
  }
  const double toward = ends[3] > ends[2] ? 1.0 : -1.0;
  const GroundSurface ground(core);
  std::optional<Mount> found;
  for (double by = 0.0; by <= kFaceSearch; by += kFaceStep) {
    const std::optional<std::int32_t> top =
        ground.top(ends[0], static_cast<std::int32_t>(std::lround(ends[2] + toward * by)));
    if (top && *top <= ends[1]) {
      found = Mount{.bite = {static_cast<double>(ends[0]), static_cast<double>(ends[1]), ends[2] + toward * (by + kBite)}};
      break;
    }
  }
  ties_.push_back({.map = map, .ends = ends, .mount = found});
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
  const Vec3 anchor = worldAt(memory, kAnchor, deckX);
  const Pulley pulley = Pulley::of(radius);
  const std::optional<Mount> mount =
      mountFor(*core, {deckX, memory.mem_r16s(kDeck + 2u), memory.mem_r16s(kDeck + 4u), memory.mem_r16s(kAnchor + 4u)});
  if (!mount) {
    rope.tube(art, wrapped, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius);
    rope.flush();
    return;
  }
  // The rope stops at the deck end, the hub, in the rope's frame the origin.
  const auto local = [&](const Vec3 &w) {
    return ropeOffset(math::subtract(w, deck));
  };
  const Vec3 away = math::normalised({0.0, 0.0, anchor[2] - deck[2]});
  const Vec3 axle = math::normalised(math::cross(away, {0.0, -1.0, 0.0}));

  // The wheel, its axle and the bracket's two arms back into the rock, iron.
  const BarArt iron{.metal = kIron};
  const Vec3 hubLocal{0.0, 0.0, 0.0};
  const Vec3 axleLocal = math::normalised(ropeOffset(axle));
  const Vec3 outward =
      math::dot(math::subtract(ropeFrame.eye(), hubLocal), axleLocal) >= 0.0 ? axleLocal : math::scale(axleLocal, -1.0);
  const double armOut = pulley.width / 2.0 + kFaceGap + pulley.arm;
  const Vec3 back = math::normalised(ropeOffset(away));
  const double armLength = math::length(local(mount->bite));
  rope.bias = 0;
  for (const double side : {-1.0, 1.0}) {
    rope.tube(iron, {}, math::add(hubLocal, math::scale(axleLocal, side * armOut)), back, armLength, pulley.arm, true);
  }
  const double axleHalf = armOut + pulley.arm;
  rope.tube(
      iron, {}, math::subtract(hubLocal, math::scale(outward, axleHalf)), outward, 2.0 * axleHalf, pulley.axle, true);
  // The groove between two flanges.
  rope.sides = kWheelSides;
  const double groove = pulley.width - 2.0 * Pulley::kFlange;
  rope.tube(
      iron, {}, math::subtract(hubLocal, math::scale(outward, groove / 2.0)), outward, groove, pulley.wheel, true);
  for (const double side : {-1.0, 1.0}) {
    const double from = side * (groove / 2.0) + (side < 0.0 ? -Pulley::kFlange : 0.0);
    rope.tube(iron, {}, math::add(hubLocal, math::scale(outward, from)), outward, Pulley::kFlange, pulley.flange, true);
  }
  rope.sides = RoundSides::kDefault;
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

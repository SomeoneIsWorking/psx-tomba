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

// The pulley on the cliff face under each anchor's lip, in world units. Walking from the anchor toward the deck, the
// lip is the last drawn ground before it falls more than kSteep units a unit across (A00's cliffs are drawn as such
// slopes) or stops; the face lies past it. The wheel hangs clear of the face with its top level with the lip, turning
// in the rope's upright plane, on an iron bracket whose arms run back into the rock under the lip.
constexpr double kLipStep = 4.0;
constexpr double kLipSearch = 200.0;
constexpr double kSteep = 6.0;
constexpr double kFaceGap = 3.0; // between the face and the wheel, and the wheel and each arm
constexpr double kBite = 8.0;    // the arms' reach into the rock past the lip
constexpr int kWheelSides = 16;
constexpr double kArcStep = std::numbers::pi / 12.0;

// The pulley's sizes from the rope's radius.
struct Pulley {
  static constexpr double kWheel = 2.0;      // in rope radii
  static constexpr double kSunk = 0.3;       // of the rope in the groove
  static constexpr double kFlange = 4.0;     // world units: each flange's width, beside the rope
  static constexpr double kFlangeRise = 0.6; // in rope radii past the groove
  static constexpr double kAxle = 0.22;      // in wheel radii
  static constexpr double kArm = 0.14;       // in wheel radii

  double wheel = 0.0; // the groove's floor
  double seat = 0.0;  // the rope's centre line round the hub
  double width = 0.0; // between the flanges' outer faces
  double flange = 0.0;
  double axle = 0.0;
  double arm = 0.0;

  static Pulley of(double rope) {
    const double wheel = kWheel * rope;
    return {.wheel = wheel,
            .seat = wheel + (1.0 - kSunk) * rope,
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

std::optional<BridgeRope::Mount>
BridgeRope::mountFor(Core &core, const std::array<std::int32_t, 4> &ends, double wheel) {
  const std::uint32_t map = core.mem_r32(GroundMap::kPointer);
  for (const Tie &tie : ties_) {
    if (tie.map == map && tie.ends == ends) {
      return tie.mount;
    }
  }
  const double towardX = ends[0] - ends[2];
  const double towardZ = ends[1] - ends[3];
  const double reach = std::hypot(towardX, towardZ);
  const GroundSurface ground(core);
  const auto topAt = [&](double by) {
    return ground.top(static_cast<std::int32_t>(std::lround(ends[2] + towardX / reach * by)),
                      static_cast<std::int32_t>(std::lround(ends[3] + towardZ / reach * by)));
  };
  std::optional<Mount> found;
  std::optional<std::int32_t> lipTop;
  double lipAt = 0.0;
  for (double by = 0.0; reach > 0.0 && by <= std::min(kLipSearch, reach); by += kLipStep) {
    const std::optional<std::int32_t> top = topAt(by);
    if (lipTop && (!top || *top - *lipTop > kSteep * (by - lipAt))) {
      // The wheel as near the face as its rim clears the face's ground, its top level with the lip.
      const double hubY = *lipTop + wheel;
      double hubAt = by + kFaceGap + wheel;
      bool clear = false;
      for (; !clear && hubAt <= by + kFaceGap + 2.0 * wheel; hubAt += kLipStep) {
        clear = true;
        for (double under = hubAt - wheel; clear && under <= hubAt + wheel; under += kLipStep) {
          const std::optional<std::int32_t> below = topAt(under);
          const double rim = hubY + std::sqrt(std::max(0.0, wheel * wheel - (under - hubAt) * (under - hubAt)));
          clear = !below || *below > rim;
        }
      }
      hubAt -= kLipStep;
      if (clear) {
        const auto at = [&](double along, double y) {
          return Vec3{ends[2] + towardX / reach * along, y, ends[3] + towardZ / reach * along};
        };
        found = Mount{.hub = at(hubAt, hubY), .bite = at(lipAt - kBite, hubY)};
      }
      break;
    }
    if (top) {
      lipTop = top;
      lipAt = by;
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
      mountFor(*core, {deckX, memory.mem_r16s(kDeck + 4u), deckX, memory.mem_r16s(kAnchor + 4u)}, pulley.wheel);
  const auto straight = [&] {
    rope.tube(art, wrapped, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius);
    rope.flush();
  };
  if (!mount) {
    straight();
    return;
  }
  // In the rope's frame: a world point, and a world direction.
  const auto local = [&](const Vec3 &w) {
    return ropeOffset(math::subtract(w, deck));
  };
  const Vec3 &hub = mount->hub;
  const Vec3 up{0.0, -1.0, 0.0};
  const Vec3 away = math::normalised({anchor[0] - deck[0], 0.0, anchor[2] - deck[2]});
  const Vec3 axle = math::normalised(math::cross(away, up));
  // The wheel's plane: h along `away`, v up, about the hub.
  const auto onWheel = [&](double h, double v) {
    return math::add(hub, math::add(math::scale(away, h), math::scale(up, v)));
  };
  // The two places a rope from `p` runs tangent to the seat, as angles from `away`, toward up.
  const double seat = pulley.seat;
  const auto tangents = [&](const Vec3 &p) -> std::optional<std::array<double, 2>> {
    const double h = math::dot(math::subtract(p, hub), away);
    const double v = math::dot(math::subtract(p, hub), up);
    const double to = std::hypot(h, v);
    if (to <= seat) {
      return std::nullopt;
    }
    const double at = std::atan2(v, h);
    const double spread = std::acos(seat / to);
    return std::array<double, 2>{at - spread, at + spread};
  };
  // The rope comes up the wheel's outer side, away from the rock, and leaves over its top for the anchor; the wrap
  // between runs over the top, so the deck's contact is taken above the anchor's.
  const auto fromDeck = tangents(deck);
  const auto toAnchor = tangents(anchor);
  if (!fromDeck || !toAnchor) {
    straight();
    return;
  }
  const auto outer = [](const std::array<double, 2> &t) {
    return std::cos(t[0]) < std::cos(t[1]) ? t[0] : t[1];
  };
  const auto upper = [](const std::array<double, 2> &t) {
    return std::sin(t[0]) > std::sin(t[1]) ? t[0] : t[1];
  };
  const double leave = std::atan2(std::sin(upper(*toAnchor)), std::cos(upper(*toAnchor)));
  double meet = std::atan2(std::sin(outer(*fromDeck)), std::cos(outer(*fromDeck)));
  if (meet < leave) {
    meet += 2.0 * std::numbers::pi;
  }
  if (meet - leave > 1.5 * std::numbers::pi) {
    straight();
    return;
  }
  // From the deck's side over the top to the anchor's side, then on to the anchor.
  std::vector<Vec3> line;
  const int arcs = std::max(1, static_cast<int>(std::ceil((meet - leave) / kArcStep)));
  for (int k = 0; k <= arcs; ++k) {
    const double a = meet + (leave - meet) * static_cast<double>(k) / arcs;
    line.push_back(local(onWheel(seat * std::cos(a), seat * std::sin(a))));
  }
  line.push_back(local(anchor));

  // The guest's stretch keeps the guest's bias; the rest sorts at its own depth.
  const Vec3 toMeet = math::normalised(line.front());
  const double reach = std::min<double>(length, math::length(line.front()));
  rope.tube(art, wrapped, {0.0, 0.0, 0.0}, toMeet, reach, radius);
  rope.bias = 0;
  line.insert(line.begin(), math::scale(toMeet, reach));
  rope.path(art, wrapped, line, radius);

  // The wheel, its axle and the bracket's two arms back into the rock, iron.
  const BarArt iron{.metal = kIron};
  const Vec3 hubLocal = local(hub);
  const Vec3 axleLocal = math::normalised(ropeOffset(axle));
  const Vec3 outward =
      math::dot(math::subtract(ropeFrame.eye(), hubLocal), axleLocal) >= 0.0 ? axleLocal : math::scale(axleLocal, -1.0);
  const double armOut = pulley.width / 2.0 + kFaceGap + pulley.arm;
  const Vec3 back = math::normalised(ropeOffset(away));
  const double armLength = math::length(math::subtract(local(mount->bite), hubLocal));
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

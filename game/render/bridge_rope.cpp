// game/render/bridge_rope.cpp — FUN_80134064 (A00). See bridge_rope.h; tomba2-decomp
// docs/notes/sector-visibility-gates.md (FUN_801341E8) for where each rope runs.
#include "bridge_rope.h"

#include "camera_lattice.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "depth_test.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "gte_registers.h"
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
constexpr std::uint32_t kBucketBias = static_cast<std::uint32_t>(-8); // the rope's; the pulley sorts at its own depth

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
constexpr std::uint32_t kView = CameraLattice::kCameraMatrix;

// The pulley's cliff: walking from behind the rope's anchor toward the deck, the last drawn ground before it falls
// more than kLipFall down a unit across.
constexpr std::int32_t kLipStep = 4;
constexpr std::int32_t kLipBehind = 100;
constexpr std::int32_t kLipReach = 200;
constexpr std::int32_t kLipFall = 2;
constexpr double kFaceGap = 4.0; // between the flanges and the lip
constexpr double kAxleOut = 3.0; // the axle past each flange
constexpr int kWheelSides = 16;

// The pulley's sizes from the rope's radius.
struct Pulley {
  static constexpr double kWheel = 2.0;      // in rope radii
  static constexpr double kFlange = 4.0;     // world units: each flange's width, beside the rope
  static constexpr double kFlangeRise = 0.6; // in rope radii past the groove
  static constexpr double kAxle = 0.22;      // in wheel radii

  double wheel = 0.0; // the groove's floor
  double width = 0.0; // between the flanges' outer faces
  double flange = 0.0;
  double axle = 0.0;

  static Pulley of(double rope) {
    const double wheel = kWheel * rope;
    return {
        .wheel = wheel, .width = 2.0 * (rope + kFlange), .flange = wheel + kFlangeRise * rope, .axle = kAxle * wheel};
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

// The wheel and its axle, iron, about the hub at the frame's origin; the axle lies along world x.
void drawPulley(RoundBars &bars, const Pulley &pulley, const Vec3 &eye) {
  const BarArt iron{.metal = kIron};
  const Vec3 outward{eye[0] >= 0.0 ? 1.0 : -1.0, 0.0, 0.0};
  const double axleHalf = pulley.width / 2.0 + kAxleOut;
  bars.tube(iron, {}, math::scale(outward, -axleHalf), outward, 2.0 * axleHalf, pulley.axle, true);
  // The groove between two flanges.
  bars.sides = kWheelSides;
  const double groove = pulley.width - 2.0 * Pulley::kFlange;
  bars.tube(iron, {}, math::scale(outward, -groove / 2.0), outward, groove, pulley.wheel, true);
  for (const double side : {-1.0, 1.0}) {
    const double from = side * (groove / 2.0) + (side < 0.0 ? -Pulley::kFlange : 0.0);
    bars.tube(iron, {}, math::scale(outward, from), outward, Pulley::kFlange, pulley.flange, true);
  }
  bars.flush();
}

} // namespace

std::optional<BridgeRope::Lip> BridgeRope::lipAt(Core &core, std::int32_t x, std::int32_t anchorZ, int toward) {
  const std::uint32_t map = core.mem_r32(GroundMap::kPointer);
  for (const Cliff &cliff : cliffs_) {
    if (cliff.map == map && cliff.x == x && cliff.anchorZ == anchorZ) {
      return cliff.lip;
    }
  }
  const GroundSurface ground(core);
  std::optional<Lip> lip;
  for (std::int32_t by = -kLipBehind; by <= kLipReach; by += kLipStep) {
    const std::int32_t z = anchorZ + toward * by;
    const std::optional<std::int32_t> top = ground.top(x, z);
    if (lip && (!top || *top - lip->y > kLipFall * kLipStep)) {
      break;
    }
    if (top) {
      lip = Lip{.y = *top, .z = z};
    }
  }
  cliffs_.push_back({.map = map, .x = x, .anchorZ = anchorZ, .lip = lip});
  return lip;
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
  const std::int32_t anchorZ = memory.mem_r16s(kAnchor + 4u);
  const int toward = deck[2] > anchorZ ? 1 : -1;
  const std::optional<Lip> lip = lipAt(*core, deckX, anchorZ, toward);
  if (!lip) {
    rope.tube(art, wrapped, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius);
    rope.flush();
    return;
  }
  // The pulley hangs against the cliff, its hub level with the lip, and the rope runs from it to
  // the deck, where its end shows.
  const Pulley pulley = Pulley::of(radius);
  const CameraLattice::Point hub{
      static_cast<std::int16_t>(deckX),
      static_cast<std::int16_t>(lip->y),
      static_cast<std::int16_t>(lip->z + toward * std::lround(pulley.flange + kFaceGap)),
  };
  const Vec3 run = ropeOffset(
      math::subtract({static_cast<double>(hub.x), static_cast<double>(hub.y), static_cast<double>(hub.z)}, deck));
  const double reach = math::length(run);
  if (reach > 0.0) {
    rope.tube(art, wrapped, run, math::scale(run, -1.0 / reach), reach, radius, true);
    rope.flush();
  }

  // Under the camera alone, from the hub, so the swinging rope's rotation never reaches the wheel.
  psx::cpu::Gte &gte = core->gte();
  std::array<std::uint32_t, psx::gte::kRotationWords + psx::gte::kTranslationWords> ropeWords{};
  for (std::uint32_t i = 0; i < ropeWords.size(); ++i) {
    ropeWords[i] = gte.readControl(psx::gte::kRotation + i);
  }
  CameraLattice::loadView(memory, hub);
  const Vec3 eye = GteFrame::read(gte).eye();
  RoundBars wheel(memory, place, visible, eye, kSite);
  drawPulley(wheel, pulley, eye);
  for (std::uint32_t i = 0; i < ropeWords.size(); ++i) {
    gte.writeControl(psx::gte::kRotation + i, ropeWords[i]);
  }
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

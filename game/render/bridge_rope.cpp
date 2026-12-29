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
#include "model_packet.h"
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
constexpr std::uint32_t kBucketBias = static_cast<std::uint32_t>(-8); // the rope's without a pulley

// The rope's art on the bridge node.
constexpr std::uint32_t kPage = 0x60u;
constexpr std::uint32_t kClut = 0x62u;
constexpr std::uint32_t kUv = 0x64u; // four halves, u | v << 8, corner order
constexpr std::uint32_t kWidth = 0x6Cu;

constexpr std::uint8_t kRawQuad = 0x2D;

// The deck end and the anchor end FUN_801341E8 leaves for the rope (x is the deck's for both).
constexpr std::uint32_t kDeck = 0x1F8000C0u;
constexpr std::uint32_t kAnchor = 0x1F8000C8u;

// The wheel's cliff: walking from behind the rope's anchor toward the deck, the last drawn ground before it falls
// more than kLipFall down a unit across.
constexpr std::int32_t kLipStep = 4;
constexpr std::int32_t kLipBehind = 100;
constexpr std::int32_t kLipReach = 200;
constexpr std::int32_t kLipFall = 2;
constexpr double kFaceGap = 4.0; // between the wheel's rim and the lip

// The wheel of the crank that lowers this bridge (FUN_80136954's third part): an octagon about its own x, its rim
// textured as wound rope of the bridge's own art.
constexpr std::uint32_t kModelTables = 0x800ECF58u; // table per group; block S at table + word S + 1
constexpr std::uint32_t kWheelGroup = 12u;
constexpr std::uint32_t kWheelModel = 13u;
constexpr std::uint32_t kBlockRecords = 0x10u;
constexpr double kWheelCorner = 66.0; // the rim's corners from the hub
constexpr double kWheelFlat = 61.0;   // and its flats
constexpr double kWindStep = std::numbers::pi / 12.0;
constexpr double kWindUnder = std::numbers::pi * 7.0 / 6.0; // its end behind the wheel, under the ledge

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

// The wheel's model about the frame's origin, each record that faces the eye.
void drawWheel(const RoundBars &bars, const psx::present::EmitMemory &guest, const Vec3 &eye) {
  const std::uint32_t table = guest.mem_r32(kModelTables + kWheelGroup * 4u);
  const std::uint32_t block = table + guest.mem_r32(table + (kWheelModel + 1u) * 4u);
  const std::uint32_t counts = guest.mem_r32(block);
  std::uint32_t record = block + kBlockRecords;
  const auto draw = [&](const ModelShape &shape, std::uint32_t count) {
    for (; count != 0u; --count, record += shape.recordBytes) {
      BarArt art{.page = guest.mem_r16(record + shape.corners[1].uv + 2u),
                 .clut = guest.mem_r16(record + shape.corners[0].uv + 2u)};
      std::array<Vec3, 4> at{};
      for (std::size_t i = 0; i < at.size(); ++i) {
        // A triangle's last corner twice.
        const ModelCorner &corner = shape.corners.at(std::min(i, static_cast<std::size_t>(shape.cornerCount) - 1u));
        at.at(i) = {static_cast<double>(guest.mem_r16s(record + corner.x)),
                    static_cast<double>(guest.mem_r16s(record + corner.y)),
                    static_cast<double>(guest.mem_r16s(record + corner.z))};
        art.uv.at(i) = guest.mem_r16(record + corner.uv);
      }
      const Vec3 outward = math::cross(math::subtract(at[2], at[0]), math::subtract(at[1], at[0]));
      if (math::dot(outward, math::subtract(eye, at[0])) > 0.0) {
        const double light = static_cast<double>(guest.mem_r8(record)) / RoundBars::kNeutral;
        bars.face(art, at, {light, light, light, light});
      }
    }
  };
  draw(kModelGt3, counts & 0xFFFFu);
  draw(kModelGt4, counts >> 16u);
}

// The rope over the wheel, about the hub: up out of the ledge behind it, over the top and down its front to where it
// leaves for the deck's corner, or, with the corner inside the wheel, to the corner's height. `toward`: the deck's
// side in z.
std::vector<Vec3> woundRope(const Vec3 &deck, int toward, double radius) {
  const double wind = kWheelFlat + radius;
  const double out = deck[2] * toward;
  const double up = -deck[1];
  const double reach = std::hypot(out, up);
  const bool clear = reach > wind;
  const double leaves =
      clear ? std::atan2(up, out) + std::acos(wind / reach) : std::asin(std::clamp(up / wind, -1.0, 1.0));
  std::vector<Vec3> points;
  const auto at = [&](double angle) {
    return Vec3{deck[0], -wind * std::sin(angle), wind * std::cos(angle) * toward};
  };
  const int steps = static_cast<int>(std::ceil((kWindUnder - leaves) / kWindStep - 0.5));
  points.reserve(static_cast<std::size_t>(std::max(steps, 0)) + 2u);
  for (int step = 0; step < steps; ++step) {
    points.push_back(at(kWindUnder - (kWindStep * step)));
  }
  points.push_back(at(leaves));
  if (clear) {
    points.push_back(deck);
  }
  return points;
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

  const auto deckX = static_cast<std::int32_t>(memory.mem_r16s(kDeck));
  const Vec3 deck = worldAt(memory, kDeck, deckX);
  const std::int32_t anchorZ = memory.mem_r16s(kAnchor + 4u);
  const int toward = deck[2] > anchorZ ? 1 : -1;
  const std::optional<Lip> lip = lipAt(*core, deckX, anchorZ, toward);
  const double radius = std::abs(half);
  const BarSpan wrapped{.repeat = kSegment};
  if (!lip) {
    RoundBars rope(memory, place, visible, GteFrame::read(core->gte()).eye(), kSite);
    rope.bias = kBucketBias;
    rope.tube(art, wrapped, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius);
    rope.flush();
    return;
  }
  // The wheel stands against the cliff, its hub level with the lip, and the rope runs over it. Both are drawn under the
  // camera alone, from the hub, so the swinging rope's rotation never reaches the wheel.
  const CameraLattice::Point hub{
      static_cast<std::int16_t>(deckX),
      static_cast<std::int16_t>(lip->y),
      static_cast<std::int16_t>(lip->z + toward * std::lround(kWheelCorner + kFaceGap)),
  };
  psx::cpu::Gte &gte = core->gte();
  std::array<std::uint32_t, psx::gte::kRotationWords + psx::gte::kTranslationWords> ropeWords{};
  for (std::uint32_t i = 0; i < ropeWords.size(); ++i) {
    ropeWords[i] = gte.readControl(psx::gte::kRotation + i);
  }
  CameraLattice::loadView(memory, hub);
  const Vec3 eye = GteFrame::read(gte).eye();
  const RoundBars bars(memory, place, visible, eye, kSite);
  drawWheel(bars, memory, eye);
  const Vec3 corner =
      math::subtract(deck, {static_cast<double>(hub.x), static_cast<double>(hub.y), static_cast<double>(hub.z)});
  bars.path(art, wrapped, woundRope(corner, toward, radius), radius, RoundBars::PathEnd::Capped);
  bars.flush();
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

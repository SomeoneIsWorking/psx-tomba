// game/render/bridge_rope.cpp — FUN_80134064 (A00). See bridge_rope.h; tomba2-decomp
// docs/notes/sector-visibility-gates.md (FUN_801341E8) for where each rope runs.
#include "bridge_rope.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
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
  RoundBars rope(memory, place, visible, ropeFrame.eye(), kDraw);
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
  const std::optional<Stake> stake =
      stakeFor(*core, {deckX, memory.mem_r16s(kDeck + 4u), deckX, memory.mem_r16s(kAnchor + 4u)});
  if (!stake) {
    rope.tube(art, wrapped, {0.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, length, radius);
    rope.flush();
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
  rope.tube(art, wrapped, {0.0, 0.0, 0.0}, toTie, reach, radius);
  rope.bias = 0;
  rope.tube(art, wrapped, math::scale(toTie, reach), toTie, math::length(tie) - reach, radius);

  const Vec3 up = math::normalised(ropeOffset({0.0, -1.0, 0.0}));
  const Vec3 base = ropeOffset({stakeX - deck[0], footY - deck[1], stakeZ - deck[2]});
  const BarArt stakeArt{
      .page = static_cast<std::uint16_t>((art.page & ~kPageBits) | kStakePage), .clut = kStakeClut, .uv = kStakeUv};
  rope.tube(stakeArt, wrapped, base, up, kStakeHeight, kStakeRadius, true);
  rope.tube(art,
            {.t1 = 0.35, .repeat = kSegment},
            math::subtract(tie, math::scale(up, kBandLength / 2.0)),
            up,
            kBandLength,
            kStakeRadius * kBandRadius);
  rope.flush();
}

void BridgeRope::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A00", kDraw, "BridgeRope::draw", [](Core *core) {
    sessionOf(core).bridgeRope.draw(core);
  });
}

} // namespace tomba::render

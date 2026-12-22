// game/render/link_mesh.cpp — LinkMesh, see link_mesh.h.
#include "link_mesh.h"

#include "core.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "projected_vertex.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace tomba::render {

namespace {

using math::Vec3;

constexpr std::uint32_t kPlainGouraudQuad = 0x38000000u;
constexpr std::size_t kQuadWords = 8;

// How finely a ring is cut: pieces per rounded end, and sides round the wire.
struct Cut {
  double wire = 0.0; // the wire's least radius on screen, in native pixels
  int arcs = 0;
  int sides = 0;
};
constexpr std::array kCuts{Cut{.wire = 1.5, .arcs = 4, .sides = 6},
                           Cut{.wire = 0.6, .arcs = 3, .sides = 4},
                           Cut{.wire = 0.0, .arcs = 2, .sides = 4}};
constexpr std::size_t kMaxSections = 10; // the finest cut: 2 * (4 + 1)
constexpr std::size_t kMaxSides = 6;

struct Turn {
  double cosine = 1.0;
  double sine = 0.0;
};
// `count` + 1 equal steps over `span` radians from `from`.
template <std::size_t Capacity> std::array<Turn, Capacity> turns(int count, double from, double span) {
  std::array<Turn, Capacity> out{};
  for (int i = 0; i <= count && static_cast<std::size_t>(i) < Capacity; ++i) {
    const double a = from + span * i / count;
    out.at(static_cast<std::size_t>(i)) = {std::cos(a), std::sin(a)};
  }
  return out;
}
struct CutTurns {
  std::array<Turn, 5> arc;
  std::array<Turn, kMaxSides + 1> round;
};
const std::array<CutTurns, kCuts.size()> &cutTurns() {
  static const std::array<CutTurns, kCuts.size()> table = [] {
    std::array<CutTurns, kCuts.size()> built{};
    for (std::size_t i = 0; i < built.size(); ++i) {
      built.at(i) = {.arc = turns<5>(kCuts.at(i).arcs, 0.0, std::numbers::pi),
                     .round = turns<kMaxSides + 1>(kCuts.at(i).sides, 0.0, 2.0 * std::numbers::pi)};
    }
    return built;
  }();
  return table;
}

double fixed16(std::uint32_t word) {
  return static_cast<std::int32_t>(word) / 65536.0;
}

} // namespace

LinkMesh::LinkMesh(Core &core,
                   const psx::present::ScreenCull &visible,
                   std::uint32_t ot,
                   std::int32_t bias,
                   const std::array<std::uint8_t, 3> &tint,
                   std::uint32_t site)
    : mCore(core), mVisible(visible), mOt(ot), mBias(bias), mSite(site), mFrame(GteFrame::read(core.gte())),
      mEye(mFrame.eye()), mFocal(core.gte().readControl(psx::gte::kH) & 0xFFFFu),
      mCentreX(fixed16(core.gte().readControl(psx::gte::kOfx))),
      mCentreY(fixed16(core.gte().readControl(psx::gte::kOfy))),
      mDepthScale(static_cast<std::int16_t>(core.gte().readControl(psx::gte::kZsf4)) * 4.0 / 4096.0) {
  for (std::size_t k = 0; k < tint.size(); ++k) {
    mTint.at(k) = static_cast<double>(tint.at(k)) / RoundBars::kNeutral;
  }
}

LinkMesh::Projected LinkMesh::project(const Vec3 &p) const {
  Vec3 view = mFrame.translation;
  for (std::size_t row = 0; row < view.size(); ++row) {
    view.at(row) += math::dot(mFrame.rotation.at(row), p);
  }
  const double scale = mFocal / view[2];
  return {.x = mCentreX + view[0] * scale, .y = mCentreY + view[1] * scale, .z = view[2]};
}

// The iron's colour at a corner whose normal's cosine to the eye is `facing`: bright only near facing it.
std::uint32_t LinkMesh::metal(double facing) const {
  const double w = facing > 0.0 ? facing * facing * facing : 0.0;
  std::uint32_t colour = 0;
  for (std::size_t k = 0; k < mTint.size(); ++k) {
    const double c = (kIron.dark.at(k) + (kIron.bright.at(k) - kIron.dark.at(k)) * w) * mTint.at(k);
    colour |= static_cast<std::uint32_t>(std::clamp(c + 0.5, 0.0, 255.0)) << (8u * k);
  }
  return colour;
}

void LinkMesh::draw(const Link &link) const {
  const double depth = mFrame.translation[2] + math::dot(mFrame.rotation[2], link.centre);
  const double reach = link.length / 2.0 + link.wire;
  // As RTPS: nothing nearer than half the projection plane's distance.
  if (depth - reach <= mFocal / 2.0) {
    return;
  }
  const Projected middle = project(link.centre);
  const double reachOnScreen = reach * mFocal / (depth - reach);
  if (middle.x + reachOnScreen < mVisible.left() || middle.x - reachOnScreen >= mVisible.right() ||
      middle.y + reachOnScreen < 0.0 || middle.y - reachOnScreen >= mVisible.rows()) {
    return;
  }
  const auto otz = static_cast<std::int32_t>(depth * mDepthScale) + mBias;
  const std::int32_t bucket = otz < 0 ? OrderingTable::kNoBucket : OrderingTable::bucketOf(otz);
  if (bucket == OrderingTable::kNoBucket) {
    return;
  }

  const double wireOnScreen = link.wire * mFocal / depth;
  const auto cut = static_cast<std::size_t>(std::ranges::find_if(kCuts,
                                                                 [&](const Cut &c) {
                                                                   return wireOnScreen >= c.wire;
                                                                 }) -
                                            kCuts.begin());
  const auto arcs = static_cast<std::size_t>(kCuts.at(cut).arcs);
  const auto sides = static_cast<std::size_t>(kCuts.at(cut).sides);
  const CutTurns &turn = cutTurns().at(cut);
  const std::size_t sections = 2 * (arcs + 1);
  if (!mCore.hostPackets.fits(sections * sides, sections * sides * kQuadWords)) {
    return;
  }

  // Each section stands on the wire's centre line (up one side, round the far end, down the other, round the near
  // end), its outward direction in the ring's plane, its other the plane's normal.
  struct Corner {
    Vec3 normal{};
    std::uint32_t colour = 0;
    psx::gte::ProjectedVertex vertex;
  };
  std::array<Vec3, kMaxSections> centre{};
  std::array<std::array<Corner, kMaxSides>, kMaxSections> corners{};
  const Vec3 flat = math::cross(link.axis, link.across);
  const Vec3 toEye = math::normalised(math::subtract(mEye, link.centre));
  const double bend = link.width / 2.0 - link.wire;
  const double straight = std::max(0.0, link.length / 2.0 - link.width / 2.0);
  for (std::size_t section = 0; section < sections; ++section) {
    const double sign = section <= arcs ? 1.0 : -1.0;
    const Turn &at = turn.arc.at(section % (arcs + 1));
    const Vec3 out = math::add(math::scale(link.across, sign * at.cosine), math::scale(link.axis, sign * at.sine));
    centre.at(section) =
        math::add(link.centre, math::add(math::scale(link.axis, sign * straight), math::scale(out, bend)));
    for (std::size_t side = 0; side < sides; ++side) {
      const Turn &round = turn.round.at(side);
      Corner &corner = corners.at(section).at(side);
      corner.normal = math::add(math::scale(out, round.cosine), math::scale(flat, round.sine));
      corner.colour = metal(math::dot(corner.normal, toEye));
      const Projected p = project(math::add(centre.at(section), math::scale(corner.normal, link.wire)));
      corner.vertex = psx::gte::ProjectedVertex::nearest({.x = static_cast<float>(p.x),
                                                          .y = static_cast<float>(p.y),
                                                          .z = static_cast<float>(p.z),
                                                          .focal = static_cast<float>(mFocal),
                                                          .centreX = static_cast<float>(mCentreX),
                                                          .centreY = static_cast<float>(mCentreY)});
    }
  }

  const psx::present::EmitMemory memory(mCore);
  const OrderingTable table(memory, mOt);
  const std::uint32_t root = table.slot(OrderingTable::kFarthestBucket);
  const std::uint32_t slot = table.slot(static_cast<std::uint32_t>(bucket));
  for (std::size_t section = 0; section < sections; ++section) {
    const std::size_t next = (section + 1) % sections;
    const Vec3 run = math::scale(math::add(centre.at(section), centre.at(next)), 0.5);
    for (std::size_t side = 0; side < sides; ++side) {
      const std::size_t beside = (side + 1) % sides;
      const std::array<const Corner *, 4> quad{&corners.at(section).at(side),
                                               &corners.at(section).at(beside),
                                               &corners.at(next).at(side),
                                               &corners.at(next).at(beside)};
      const Vec3 out = math::normalised(
          math::add(math::add(quad[0]->normal, quad[1]->normal), math::add(quad[2]->normal, quad[3]->normal)));
      if (math::dot(out, math::subtract(mEye, math::add(run, math::scale(out, link.wire)))) <= 0.0) {
        continue;
      }
      psx::gpu::PacketBuffer<kQuadWords> packet;
      for (std::size_t c = 0; c < quad.size(); ++c) {
        packet.store(c * 2, quad.at(c)->colour | (c == 0 ? kPlainGouraudQuad : 0u));
        packet.storeVertex(c * 2 + 1, quad.at(c)->vertex);
      }
      mCore.hostPackets.insertAfter(mCore, root, slot, packet.view(), mSite);
    }
  }
}

} // namespace tomba::render

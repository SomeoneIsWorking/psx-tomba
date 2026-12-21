// game/render/chain_model.cpp — ChainModel, see chain_model.h.
#include "chain_model.h"

#include "core.h"
#include "depth_test.h"
#include "horizontal_visibility_cull.h"
#include "quad_rtpt_submit.h"
#include "round_bar.h"

#include <array>
#include <cmath>

namespace tomba::render {

namespace {

using math::Vec3;

// FUN_80128B08's POLY_GT4 template: each corner's colour word.
constexpr std::array<std::uint32_t, 4> kColour{4u, 0x10u, 0x1Cu, 0x28u};
constexpr std::uint8_t kRawTexture = 0x01; // the code bit for texels unlit

// Links in units of the piece's width, as the art draws them: two links per piece, each ring 10 of its 16 texels wide
// with wire 3 texels thick, long enough that each link's ends pass through its neighbours.
constexpr double kWidth = 10.0 / 16.0;
constexpr double kWire = 1.5 / 16.0;
constexpr int kSides = 6; // round the wire, Gouraud-lit

Vec3 cornerAt(const psx::present::EmitMemory &memory, std::uint32_t at) {
  return {static_cast<double>(memory.mem_r16s(at)),
          static_cast<double>(memory.mem_r16s(at + 2u)),
          static_cast<double>(memory.mem_r16s(at + 4u))};
}

} // namespace

bool ChainModel::draw(Core &core, const ListCall &call) {
  const psx::present::EmitMemory memory(core);
  std::array<Vec3, 4> corner{};
  for (std::uint32_t i = 0; i < 4u; ++i) {
    corner[i] = cornerAt(memory, call.a1 + i * 8u);
  }
  const long tall = std::lround(corner[2][1] - corner[0][1]);
  const bool end = tall == kEnd;
  if (!end && tall != kPitch) {
    return false;
  }
  const auto visible = horizontal_cull::forDrawWindow(&core);
  const Vec3 eye = GteFrame::read(core.gte()).eye();
  const RoundBars::Place place{.templateAt = call.list, .cornersAt = call.a1, .sp = call.sp, .ot = call.ot};
  RoundBars bars(memory, place, visible, eye, kSite);
  bars.sides = kSides;
  bars.bias = call.count;

  const BarArt art{.metal = kIron}; // under the guest's corner light
  if ((memory.mem_r8(call.list + 7u) & kRawTexture) == 0u) {
    for (std::uint32_t k = 0; k < 3u; ++k) {
      std::uint32_t sum = 0;
      for (const std::uint32_t at : kColour) {
        sum += memory.mem_r8(call.list + at + k);
      }
      bars.tint[k] = static_cast<std::uint8_t>(sum / 4u);
    }
  }

  const Vec3 top = math::scale(math::add(corner[0], corner[1]), 0.5);
  const Vec3 bottom = math::scale(math::add(corner[2], corner[3]), 0.5);
  // The end piece leans off the chain's line; its link hangs along it.
  const Vec3 axis = end ? Vec3{0.0, 1.0, 0.0} : math::normalised(math::subtract(bottom, top));
  const Vec3 across = math::normalised(math::subtract(corner[1], corner[0]));
  const Vec3 facing = math::normalised(math::cross(across, axis));
  const double span = math::length(math::subtract(corner[1], corner[0]));
  const double wire = span * kWire;
  const double width = span * kWidth;
  const double pitch = end ? kPitch / 2.0 : math::length(math::subtract(bottom, top)) / 2.0;
  const double length = pitch + 4.0 * wire;

  // The links' own extent facing the eye, not the flat piece, which has none seen edge-on.
  const Vec3 last = end ? top : math::add(top, math::scale(axis, pitch));
  const Vec3 above = math::subtract(top, math::scale(axis, length / 2.0));
  const Vec3 below = math::add(last, math::scale(axis, length / 2.0));
  const Vec3 side = math::scale(math::normalised(math::cross(math::subtract(eye, top), axis)), width / 2.0);
  if (!bars.reaches(
          {math::subtract(above, side), math::add(above, side), math::subtract(below, side), math::add(below, side)})) {
    return true;
  }

  bars.ring(art, {}, top, axis, across, length, width, wire);
  if (!end) {
    bars.ring(art, {}, last, axis, facing, length, width, wire);
  }
  return bars.flush();
}

void ChainModel::markDepth(Core &core) {
  core.depthTest.mark(kSite, psx::present::DepthOrder::Polygon);
}

} // namespace tomba::render

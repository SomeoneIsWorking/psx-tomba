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

// FUN_80128B08's POLY_GT4 template: each corner's colour word and UV half, the CLUT and the page.
constexpr std::array<std::uint32_t, 4> kColour{4u, 0x10u, 0x1Cu, 0x28u};
constexpr std::array<std::uint32_t, 4> kUv{0x0Cu, 0x18u, 0x24u, 0x30u};
constexpr std::uint32_t kClut = 0x0Eu;
constexpr std::uint32_t kPage = 0x1Au;
constexpr std::uint8_t kRawTexture = 0x01; // the code bit for texels unlit

// Links in units of the piece's width, as the art draws them: two links per piece, each ring 10 of its 16 texels wide
// with wire 3 texels thick, long enough that each link's ends pass through its neighbours.
constexpr double kWidth = 10.0 / 16.0;
constexpr double kWire = 1.5 / 16.0;
constexpr int kSides = 6; // round the wire, Gouraud-lit
// The wire's metal on the art (16 x 16 texels a piece): row 14 of the face-on link's rim between its lit edge (texel 1)
// and its dark one (texel 4); the links' own light shades it.
constexpr BarSpan kRim{.s0 = 2.5 / 16.0, .s1 = 2.5 / 16.0, .t0 = 14.0 / 16.0, .t1 = 14.0 / 16.0};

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
  if (std::lround(corner[2][1] - corner[0][1]) != kPitch) {
    return false;
  }
  const auto visible = horizontal_cull::forDrawWindow(&core);
  if (!QuadRtptSubmit::project(memory, call, visible, QuadRtptSubmit::kGt4)) {
    return false; // the guest submit culls it the same way
  }
  const RoundBars::Place place{.templateAt = call.list, .cornersAt = call.a1, .sp = call.sp, .ot = call.ot};
  RoundBars bars(memory, place, visible, GteFrame::read(core.gte()).eye(), kSite);
  bars.sides = kSides;

  BarArt art{.page = memory.mem_r16(call.list + kPage), .clut = memory.mem_r16(call.list + kClut)};
  for (std::size_t i = 0; i < 4u; ++i) {
    art.uv[i] = memory.mem_r16(call.list + kUv[i]);
  }
  if ((memory.mem_r8(call.list + 7u) & kRawTexture) == 0u) {
    for (std::uint32_t k = 0; k < 3u; ++k) {
      std::uint32_t sum = 0;
      for (const std::uint32_t at : kColour) {
        sum += memory.mem_r8(call.list + at + k);
      }
      bars.tint[k] = static_cast<std::uint8_t>(sum / 4u);
    }
  }
  bars.bias = call.count;

  const Vec3 top = math::scale(math::add(corner[0], corner[1]), 0.5);
  const Vec3 bottom = math::scale(math::add(corner[2], corner[3]), 0.5);
  const Vec3 axis = math::normalised(math::subtract(bottom, top));
  const Vec3 across = math::normalised(math::subtract(corner[1], corner[0]));
  const Vec3 facing = math::normalised(math::cross(across, axis));
  const double span = math::length(math::subtract(corner[1], corner[0]));
  const double wire = span * kWire;
  const double width = span * kWidth;
  const double pitch = math::length(math::subtract(bottom, top)) / 2.0;
  const double length = pitch + 4.0 * wire;
  bars.ring(art, kRim, top, axis, across, length, width, wire);
  bars.ring(art, kRim, math::add(top, math::scale(axis, pitch)), axis, facing, length, width, wire);

  return bars.flush();
}

void ChainModel::markDepth(Core &core) {
  core.depthTest.mark(kSite, psx::present::DepthOrder::Polygon);
}

} // namespace tomba::render

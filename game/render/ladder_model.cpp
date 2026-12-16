// game/render/ladder_model.cpp — LadderModel. See ladder_model.h.
#include "ladder_model.h"

#include "core.h"
#include "guest_ordering_table.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tomba::render {
namespace {

using math::Vec3;

// A00's ladder arts (tomba2-decomp docs/notes/a00-fences.md): the pole ladder (page 0xB, CLUT 0x3EF3) in quarters,
// the rope ladder (page 0xC, CLUT 0x3032).
constexpr std::array<std::array<std::uint16_t, 2>, 2> kLadders{{{0x000Bu, 0x3EF3u}, {0x000Cu, 0x3032u}}};
// A column opaque down this share of the art's height is a rail; a row opaque across this share of the rest, a rung.
constexpr double kRailShare = 0.7;
constexpr double kRungShare = 0.4;
// Sides around each bar, and the shade of a side turned from the eye against one facing it.
constexpr int kSides = 8;
constexpr double kEdgeShade = 0.45;

std::uint32_t shade(std::uint32_t rgb, double light) {
  std::uint32_t out = 0;
  for (std::uint32_t channel = 0; channel < 24u; channel += 8u) {
    const double value = static_cast<double>((rgb >> channel) & 0xFFu) * light;
    out |= static_cast<std::uint32_t>(std::clamp(std::lround(value), 0L, 255L)) << channel;
  }
  return out;
}

} // namespace

bool LadderModel::isLadder(const psx::present::EmitMemory &memory, std::uint32_t record) {
  const GroundCard::Art art = GroundCard::artOf(memory, record);
  return std::ranges::any_of(kLadders, [&art](const std::array<std::uint16_t, 2> &ladder) {
    return (art.page & 0x1Fu) == ladder[0] && art.clut == ladder[1];
  });
}

const std::vector<LadderModel::Bar> &LadderModel::bars(Core &core, const GroundCard::Art &art) {
  auto shape = std::ranges::find_if(shapes_, [&art](const Shape &s) {
    return s.art == art;
  });
  if (shape == shapes_.end()) {
    shapes_.push_back({.art = art});
    shape = std::prev(shapes_.end());
  }
  if (!shape->texels.read(core, art)) {
    return shape->bars;
  }
  const CardTexels &texels = shape->texels;
  const int width = texels.width();
  const int height = texels.height();
  std::vector<Bar> &out = shape->bars;
  out.clear();

  std::vector<bool> rail(static_cast<std::size_t>(width), false);
  for (int s = 0; s < width; ++s) {
    int opaque = 0;
    for (int t = 0; t < height; ++t) {
      opaque += texels.opaque(s, t) ? 1 : 0;
    }
    rail[static_cast<std::size_t>(s)] = opaque >= kRailShare * height;
  }
  for (int s = 0; s < width;) {
    if (!rail[static_cast<std::size_t>(s)]) {
      ++s;
      continue;
    }
    int end = s + 1;
    while (end < width && rail[static_cast<std::size_t>(end)]) {
      ++end;
    }
    out.push_back({.rail = true, .across0 = s, .across1 = end, .along0 = 0, .along1 = height});
    s = end;
  }

  const auto rest = static_cast<int>(std::ranges::count(rail, false));
  const auto rung = [&](int t) {
    int opaque = 0;
    for (int s = 0; s < width; ++s) {
      opaque += !rail[static_cast<std::size_t>(s)] && texels.opaque(s, t) ? 1 : 0;
    }
    return rest > 0 && opaque >= kRungShare * rest;
  };
  for (int t = 0; t < height;) {
    if (!rung(t)) {
      ++t;
      continue;
    }
    int end = t + 1;
    while (end < height && rung(end)) {
      ++end;
    }
    int first = width;
    int last = -1;
    for (int row = t; row < end; ++row) {
      for (int s = 0; s < width; ++s) {
        if (texels.opaque(s, row)) {
          first = std::min(first, s);
          last = std::max(last, s);
        }
      }
    }
    out.push_back({.rail = false, .across0 = t, .across1 = end, .along0 = first, .along1 = last + 1});
    t = end;
  }
  return out;
}

std::uint32_t LadderModel::draw(const psx::present::EmitMemory &memory, const Draw &draw) {
  Core &core = memory.core();
  psx::cpu::Gte &gte = core.gte();
  const GroundCard card(memory, draw.record);
  const GroundCard::Art &art = card.art();
  const Vec3 viewer = groundEye(memory);
  const Vec3 normal = card.normalToward(viewer);
  const Vec3 acrossS = math::normalised(math::subtract(card.at(1.0, 0.0), card.at(0.0, 0.0)));
  const Vec3 acrossT = math::normalised(math::subtract(card.at(0.0, 1.0), card.at(0.0, 0.0)));
  const double texel = card.texel();
  const std::uint32_t rgb = memory.mem_r32(draw.packet + 4u) & 0xFFFFFFu;
  const std::uint32_t clut = memory.mem_r32(draw.packet + 12u) & 0xFFFF0000u;
  const std::uint32_t page = memory.mem_r32(draw.packet + 24u) & 0xFFFF0000u;
  const OrderingTable table(memory, draw.ot);
  const PacketPool packets(memory);
  std::uint32_t pool = draw.end;

  for (const Bar &bar : bars(core, art)) {
    const double centre = 0.5 * (bar.across0 + bar.across1);
    const double radius = 0.5 * (bar.across1 - bar.across0) * texel;
    const Vec3 &around = bar.rail ? acrossS : acrossT;
    // The axis's ends on the card, and a point of the bar's surface at angle `a` from the eye's side.
    const Vec3 start = bar.rail ? card.at(centre, bar.along0) : card.at(bar.along0, centre);
    const Vec3 end = bar.rail ? card.at(centre, bar.along1) : card.at(bar.along1, centre);
    const auto outward = [&](double a) {
      return math::add(math::scale(normal, std::cos(a)), math::scale(around, std::sin(a)));
    };
    // The texel across the bar at angle `a`, the front half spread over the run and the back half mirrored.
    const auto acrossTexel = [&](double a) {
      const double c = bar.across0 + (bar.across1 - bar.across0) * (0.5 + 0.5 * std::sin(a));
      return static_cast<std::uint32_t>(std::clamp(std::lround(c), static_cast<long>(bar.across0),
                                                   static_cast<long>(bar.across1 - 1)));
    };
    const auto uv = [&](std::uint32_t across, int along) {
      const std::uint32_t s = bar.rail ? across : static_cast<std::uint32_t>(along);
      const std::uint32_t t = bar.rail ? static_cast<std::uint32_t>(along) : across;
      return ((art.u0 + s) & 0xFFu) | (((art.v0 + t) & 0xFFu) << 8u);
    };
    for (int side = 0; side < kSides; ++side) {
      const double a0 = (2.0 * std::numbers::pi * side / kSides) - std::numbers::pi;
      const double a1 = (2.0 * std::numbers::pi * (side + 1) / kSides) - std::numbers::pi;
      const Vec3 middle = outward(0.5 * (a0 + a1));
      const Vec3 mid = math::add(math::lerp(start, end, 0.5), math::scale(middle, radius));
      if (math::dot(middle, math::subtract(viewer, mid)) <= 0.0) {
        continue;
      }
      const Vec3 o0 = math::scale(outward(a0), radius);
      const Vec3 o1 = math::scale(outward(a1), radius);
      const ProjectedQuad quad =
          projectGround(gte, {math::add(start, o0), math::add(start, o1), math::add(end, o0), math::add(end, o1)});
      if (!quad.valid) {
        continue;
      }
      const std::uint32_t lit0 = shade(rgb, kEdgeShade + (1.0 - kEdgeShade) * std::max(0.0, std::cos(a0)));
      const std::uint32_t lit1 = shade(rgb, kEdgeShade + (1.0 - kEdgeShade) * std::max(0.0, std::cos(a1)));
      const std::uint32_t c0 = acrossTexel(a0);
      const std::uint32_t c1 = acrossTexel(a1);
      pool = linkCardQuad(memory,
                          table,
                          packets,
                          pool,
                          draw.bucket,
                          {.vertices = quad.vertices,
                           .uv = {uv(c0, bar.along0), uv(c1, bar.along0), uv(c0, bar.along1), uv(c1, bar.along1)},
                           .rgb = {lit0, lit1, lit0, lit1},
                           .clut = clut,
                           .page = page});
    }
  }
  return pool;
}

} // namespace tomba::render

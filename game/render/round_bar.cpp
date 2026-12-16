// game/render/round_bar.cpp — RoundBars, see round_bar.h.
#include "round_bar.h"

#include "core.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "list_job.h"
#include "quad_rtpt_submit.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tomba::render {

namespace {

using math::Vec3;

constexpr std::uint8_t kShadedQuad = 0x2C;
constexpr std::uint32_t kTemplateWords = 10u; // a POLY_FT4 with its tag
constexpr std::uint32_t kCornerBytes = 4u * 8u;
constexpr std::uint32_t kSubmitFrameBytes = 16u; // FUN_8003B320 scratches this much below its sp
constexpr double kEdgeShade = 0.45;
constexpr double kCapShade = 0.85;
constexpr int kArcPieces = 3;         // per rounded end of a ring
constexpr double kJointOverlap = 0.4; // a ring piece runs on past each joint by this many wire radii

int pieces(const BarSpan &span, double length) {
  return span.repeat > 0.0 ? static_cast<int>(std::ceil(length / span.repeat)) : 1;
}

} // namespace

double RoundSides::edge(int j, int sides) {
  return -std::numbers::pi + 2.0 * std::numbers::pi * j / sides;
}

double RoundSides::light(double a) {
  return kEdgeShade + (1.0 - kEdgeShade) * std::max(0.0, std::cos(a));
}

double RoundSides::across(double a) {
  return 0.5 + 0.5 * std::sin(a);
}

std::uint16_t BarArt::texel(double s, double t) const {
  const auto at = [&](int shift) {
    const auto c = [&](std::size_t i) {
      return static_cast<double>((uv[i] >> shift) & 0xFFu);
    };
    const double top = c(0) + (c(1) - c(0)) * s;
    const double bottom = c(2) + (c(3) - c(2)) * s;
    return static_cast<std::uint16_t>(std::clamp(std::lround(top + (bottom - top) * t), 0L, 255L));
  };
  return static_cast<std::uint16_t>(at(0) | (at(8) << 8));
}

GteFrame GteFrame::read(psx::cpu::Gte &gte) {
  GteFrame frame;
  for (std::uint32_t i = 0; i < 9u; ++i) {
    const std::uint32_t word = gte.readControl(psx::gte::kRotation + i / 2u);
    const auto value = static_cast<std::int16_t>(i % 2u == 0u ? word & 0xFFFFu : word >> 16u);
    frame.rotation[i / 3u][i % 3u] = value / 4096.0;
  }
  for (std::uint32_t i = 0; i < 3u; ++i) {
    frame.translation[i] = static_cast<std::int32_t>(gte.readControl(psx::gte::kTranslationX + i));
  }
  return frame;
}

Vec3 GteFrame::toLocal(const Vec3 &v) const {
  return {rotation[0][0] * v[0] + rotation[1][0] * v[1] + rotation[2][0] * v[2],
          rotation[0][1] * v[0] + rotation[1][1] * v[1] + rotation[2][1] * v[2],
          rotation[0][2] * v[0] + rotation[1][2] * v[1] + rotation[2][2] * v[2]};
}

Vec3 GteFrame::eye() const {
  return math::scale(toLocal(translation), -1.0);
}

RoundBars::RoundBars(const psx::present::EmitMemory &memory,
                     const Place &place,
                     const psx::present::ScreenCull &visible,
                     const Vec3 &eye,
                     std::optional<std::uint32_t> hostSite)
    : mHost(hostSite ? std::make_unique<psx::present::HostMemory>() : nullptr), mGuest(memory),
      mMemory(mHost ? psx::present::EmitMemory(memory.core(), *mHost) : memory), mHostSite(hostSite), mPlace(place),
      mVisible(visible), mEye(eye) {
  if (mHost) {
    mHost->zero(place.templateAt, kTemplateWords * 4u);
    mHost->zero(place.cornersAt, kCornerBytes);
    mHost->zero(place.sp - kSubmitFrameBytes, kSubmitFrameBytes);
  }
}

RoundBars::~RoundBars() = default;

bool RoundBars::hostFits(int quads) const {
  return mGuest.core().hostPackets.fits(static_cast<std::size_t>(quads),
                                        static_cast<std::size_t>(quads) * (kTemplateWords - 1u));
}

int RoundBars::tubeQuads(const BarSpan &span, double length, bool capped) const {
  return pieces(span, length) * (sides / 2 + 1) + (capped ? sides / 2 : 0);
}

int RoundBars::ringQuads() const {
  return (2 + 2 * kArcPieces) * (sides / 2 + 1);
}

void RoundBars::corner(std::uint32_t i, const Vec3 &p) const {
  const std::uint32_t at = mPlace.cornersAt + i * 8u;
  for (std::uint32_t k = 0; k < 3u; ++k) {
    mMemory.mem_w16(at + k * 2u, static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(p[k]))));
  }
}

void RoundBars::quad(const BarArt &art,
                     const std::array<Vec3, 4> &at,
                     const std::array<std::array<double, 2>, 4> &st,
                     double shade) const {
  const std::uint32_t tmpl = mPlace.templateAt;
  for (std::uint32_t i = 0; i < 4u; ++i) {
    corner(i, at[i]);
  }
  for (std::uint32_t k = 0; k < 3u; ++k) {
    mMemory.mem_w8(tmpl + 4u + k, static_cast<std::uint8_t>(std::lround(tint[k] * shade)));
  }
  mMemory.mem_w8(tmpl + 7u, kShadedQuad);
  mMemory.mem_w16(tmpl + 0x0Cu, art.texel(st[0][0], st[0][1]));
  mMemory.mem_w16(tmpl + 0x0Eu, art.clut);
  mMemory.mem_w16(tmpl + 0x14u, art.texel(st[1][0], st[1][1]));
  mMemory.mem_w16(tmpl + 0x16u, art.page);
  mMemory.mem_w16(tmpl + 0x1Cu, art.texel(st[2][0], st[2][1]));
  mMemory.mem_w16(tmpl + 0x24u, art.texel(st[3][0], st[3][1]));
  submit();
}

void RoundBars::submit() const {
  const ListCall call{
      .list = mPlace.templateAt, .ot = mPlace.ot, .count = bias, .sp = mPlace.sp, .a1 = mPlace.cornersAt};
  if (!mHostSite) {
    QuadRtptSubmit::submit(mMemory, call, mVisible, QuadRtptSubmit::kFt4);
    return;
  }
  const std::optional<QuadRtptSubmit::Projected> projected =
      QuadRtptSubmit::project(mMemory, call, mVisible, QuadRtptSubmit::kFt4);
  if (!projected) {
    return;
  }
  std::array<std::uint32_t, kTemplateWords - 1u> body{};
  std::array<psx::gte::WordPlace, kTemplateWords - 1u> places{};
  mMemory.readWords(mPlace.templateAt + 4u, body);
  mMemory.readPlaces(mPlace.templateAt + 4u, places);
  const OrderingTable table(mGuest, mPlace.ot);
  Core &core = mGuest.core();
  core.hostPackets.insertAfter(
      core, table.slot(OrderingTable::kFarthestBucket), table.slot(projected->bucket), {body, places}, *mHostSite);
}

void RoundBars::tube(const BarArt &art,
                     const BarSpan &span,
                     const Vec3 &base,
                     const Vec3 &axis,
                     double length,
                     double radius,
                     bool capped) const {
  Vec3 toward = math::subtract(mEye, base);
  toward = math::subtract(toward, math::scale(axis, math::dot(toward, axis)));
  if (length <= 0.0 || math::length(toward) < 1e-6) {
    return;
  }
  const Vec3 front = math::normalised(toward);
  const Vec3 side = math::cross(front, axis);
  const auto around = [&](double a) {
    return math::add(math::scale(front, radius * std::cos(a)), math::scale(side, radius * std::sin(a)));
  };
  const auto edge = [&](int j) {
    return RoundSides::edge(j, sides);
  };
  const double step = span.repeat > 0.0 ? span.repeat : length;
  for (double from = 0.0; from < length; from += step) {
    const double to = std::min(length, from + step);
    const Vec3 near = math::add(base, math::scale(axis, from));
    const Vec3 far = math::add(base, math::scale(axis, to));
    for (int j = 0; j < sides; ++j) {
      const double a0 = edge(j);
      const double a1 = edge(j + 1);
      if (std::cos(a0) <= 0.0 && std::cos(a1) <= 0.0) {
        continue;
      }
      const double s0 = span.s0 + (span.s1 - span.s0) * RoundSides::across(a0);
      const double s1 = span.s0 + (span.s1 - span.s0) * RoundSides::across(a1);
      quad(art,
           {math::add(near, around(a0)),
            math::add(near, around(a1)),
            math::add(far, around(a0)),
            math::add(far, around(a1))},
           {{{s0, span.t0}, {s1, span.t0}, {s0, span.t1}, {s1, span.t1}}},
           RoundSides::light((a0 + a1) / 2.0));
    }
  }
  const Vec3 end = math::add(base, math::scale(axis, length));
  if (!capped || math::dot(math::subtract(mEye, end), axis) <= 0.0) {
    return;
  }
  // A fan of quads from the centre, two sides each.
  const auto st = [](double a) {
    return std::array<double, 2>{RoundSides::across(a), 0.5 + 0.5 * std::cos(a)};
  };
  for (int j = 0; j < sides; j += 2) {
    quad(art,
         {end,
          math::add(end, around(edge(j))),
          math::add(end, around(edge(j + 2))),
          math::add(end, around(edge(j + 1)))},
         {{{0.5, 0.5}, st(edge(j)), st(edge(j + 2)), st(edge(j + 1))}},
         kCapShade);
  }
}

void RoundBars::ring(const BarArt &art,
                     const BarSpan &span,
                     const Vec3 &centre,
                     const Vec3 &axis,
                     const Vec3 &normal,
                     double length,
                     double width,
                     double wire) const {
  const Vec3 across = math::normalised(math::cross(normal, axis));
  const double bend = width / 2.0 - wire; // the wire's centre line round each end
  const double straight = std::max(0.0, length / 2.0 - width / 2.0);
  // The centre line: up one side, round the far end, down the other, round the near end.
  std::array<Vec3, 2 * (kArcPieces + 1)> line{};
  std::size_t n = 0;
  for (const double sign : {1.0, -1.0}) {
    const Vec3 end = math::add(centre, math::scale(axis, sign * straight));
    for (int k = 0; k <= kArcPieces; ++k) {
      const double a = std::numbers::pi * k / kArcPieces;
      line.at(n++) = math::add(
          end, math::add(math::scale(across, sign * bend * std::cos(a)), math::scale(axis, sign * bend * std::sin(a))));
    }
  }
  const double overlap = wire * kJointOverlap;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const Vec3 &from = line.at(i);
    const Vec3 &to = line.at((i + 1) % line.size());
    const double reach = math::length(math::subtract(to, from));
    if (reach < 1e-6) {
      continue;
    }
    const Vec3 along = math::scale(math::subtract(to, from), 1.0 / reach);
    tube(art, span, math::subtract(from, math::scale(along, overlap)), along, reach + 2.0 * overlap, wire);
  }
}

} // namespace tomba::render

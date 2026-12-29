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
#include <vector>

namespace tomba::render {

namespace {

using math::Vec3;

constexpr std::uint8_t kShadedQuad = 0x2C;
constexpr std::uint8_t kGouraudQuad = 0x3C;
constexpr std::uint8_t kFlatQuad = 0x28;
constexpr std::uint8_t kPlainGouraudQuad = 0x38;
// A bare quad: a POLY_G4 (host) or POLY_F4 (guest pool), kept whatever its area.
constexpr QuadRtptSubmit::Layout kHostPlainQuad{.templateWords = 9u, .screen = {8u, 0x10u, 0x18u, 0x20u}};
constexpr QuadRtptSubmit::Layout kGuestPlainQuad{.templateWords = 6u, .screen = {8u, 0x0Cu, 0x10u, 0x14u}};
// A host quad: a POLY_GT4 with its tag, kept whatever its area.
constexpr QuadRtptSubmit::Layout kHostQuad{
    .templateWords = QuadRtptSubmit::kGt4.templateWords, .screen = QuadRtptSubmit::kGt4.screen, .flatArea = -1};
constexpr std::uint32_t kCornerBytes = 4u * 8u;
constexpr std::uint32_t kSubmitFrameBytes = 16u; // FUN_8003B320 scratches this much below its sp
constexpr double kEdgeShade = 0.45;
constexpr double kScreenReach = 1000.0; // RTPS saturates a corner past 1023 pixels and its quad is refused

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
      mTemplate(hostSite ? place.sp - kSubmitFrameBytes - kHostQuad.templateWords * 4u : place.templateAt),
      mVisible(visible), mEye(eye) {
  if (mHost) {
    mHost->zero(mTemplate, kHostQuad.templateWords * 4u);
    mHost->zero(place.cornersAt, kCornerBytes);
    mHost->zero(place.sp - kSubmitFrameBytes, kSubmitFrameBytes);
  }
}

RoundBars::~RoundBars() = default;

bool RoundBars::hostFits(int quads) const {
  return mGuest.core().hostPackets.fits(static_cast<std::size_t>(quads),
                                        static_cast<std::size_t>(quads) * (kHostQuad.templateWords - 1u));
}

void RoundBars::corner(std::uint32_t i, const Vec3 &p) const {
  const std::uint32_t at = mPlace.cornersAt + i * 8u;
  for (std::uint32_t k = 0; k < 3u; ++k) {
    mMemory.mem_w16(at + k * 2u, static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(p[k]))));
  }
}

void RoundBars::hold(const BarArt &art,
                     const std::array<Vec3, 4> &at,
                     const std::array<std::array<double, 2>, 4> &st,
                     const std::array<double, 4> &light) const {
  Vec3 middle{};
  for (const Vec3 &corner : at) {
    middle = math::add(middle, math::scale(corner, 0.25));
  }
  mHeld.push_back({.art = art,
                   .at = at,
                   .st = st,
                   .light = light,
                   .depth = math::length(math::subtract(mEye, middle)),
                   .bias = bias});
}

Vec3 RoundBars::cued(const Vec3 &colour, const Vec3 &at) const {
  if (!cue) {
    return colour;
  }
  const GteFrame frame = GteFrame::read(mGuest.core().gte());
  const double depth = math::dot(frame.rotation[2], at) + frame.translation[2];
  return math::lerp(colour, cue->far, cue->share.value_or(std::clamp(depth / Cue::kWhole, 0.0, 1.0)));
}

void RoundBars::quad(const Face &face) const {
  const BarArt &art = face.art;
  const auto &at = face.at;
  const auto &st = face.st;
  const auto &light = face.light;
  for (std::uint32_t i = 0; i < 4u; ++i) {
    corner(i, at[i]);
  }
  const auto store = [&](std::uint32_t to, const Vec3 &colour, const Vec3 &corner) {
    const Vec3 shown = cued(colour, corner);
    for (std::uint32_t k = 0; k < 3u; ++k) {
      mMemory.mem_w8(to + k, static_cast<std::uint8_t>(std::clamp(std::lround(shown.at(k)), 0L, 255L)));
    }
  };
  const auto colour = [&](std::uint32_t to, double shade, const Vec3 &corner) {
    store(to, {tint[0] * shade, tint[1] * shade, tint[2] * shade}, corner);
  };
  // A metal's colour at a corner's light: the bright end only near facing the eye, under the tint as a scale.
  const auto metal = [&](std::uint32_t to, double shade, const Vec3 &corner) {
    const double w = std::pow(std::clamp((shade - kEdgeShade) / (1.0 - kEdgeShade), 0.0, 1.0), 3.0);
    Vec3 c{};
    for (std::uint32_t k = 0; k < 3u; ++k) {
      c.at(k) = (art.metal->dark[k] + (art.metal->bright[k] - art.metal->dark[k]) * w) * tint[k] / kNeutral;
    }
    store(to, c, corner);
  };
  if (art.metal) {
    if (mHostSite) {
      for (std::uint32_t i = 0; i < 4u; ++i) {
        metal(mTemplate + 4u + i * 8u, light[i], at[i]);
      }
      mMemory.mem_w8(mTemplate + 7u, kPlainGouraudQuad);
    } else {
      metal(mTemplate + 4u, (light[0] + light[1] + light[2] + light[3]) / 4.0, at[0]);
      mMemory.mem_w8(mTemplate + 7u, kFlatQuad);
    }
    submit(face.bias, false);
    return;
  }
  if (mHostSite) {
    for (std::uint32_t i = 0; i < 4u; ++i) {
      colour(mTemplate + 4u + i * 12u, light[i], at[i]);
      mMemory.mem_w16(mTemplate + 0x0Cu + i * 12u, art.texel(st[i][0], st[i][1]));
    }
    mMemory.mem_w8(mTemplate + 7u, kGouraudQuad);
    mMemory.mem_w16(mTemplate + 0x0Eu, art.clut);
    mMemory.mem_w16(mTemplate + 0x1Au, art.page);
  } else {
    colour(mTemplate + 4u, (light[0] + light[1] + light[2] + light[3]) / 4.0, at[0]);
    mMemory.mem_w8(mTemplate + 7u, kShadedQuad);
    mMemory.mem_w16(mTemplate + 0x0Cu, art.texel(st[0][0], st[0][1]));
    mMemory.mem_w16(mTemplate + 0x0Eu, art.clut);
    mMemory.mem_w16(mTemplate + 0x14u, art.texel(st[1][0], st[1][1]));
    mMemory.mem_w16(mTemplate + 0x16u, art.page);
    mMemory.mem_w16(mTemplate + 0x1Cu, art.texel(st[2][0], st[2][1]));
    mMemory.mem_w16(mTemplate + 0x24u, art.texel(st[3][0], st[3][1]));
  }
  submit(face.bias, true);
}

void RoundBars::submit(std::uint32_t at, bool textured) const {
  const ListCall call{.list = mTemplate, .ot = mPlace.ot, .count = at, .sp = mPlace.sp, .a1 = mPlace.cornersAt};
  if (!mHostSite) {
    QuadRtptSubmit::submit(mMemory, call, mVisible, textured ? QuadRtptSubmit::kFt4 : kGuestPlainQuad);
    return;
  }
  const QuadRtptSubmit::Layout &layout = textured ? kHostQuad : kHostPlainQuad;
  const std::optional<QuadRtptSubmit::Projected> projected = QuadRtptSubmit::project(mMemory, call, mVisible, layout);
  if (!projected) {
    return;
  }
  std::array<std::uint32_t, kHostQuad.templateWords - 1u> body{};
  std::array<psx::gte::WordPlace, kHostQuad.templateWords - 1u> places{};
  const std::size_t words = layout.templateWords - 1u;
  mMemory.readWords(mTemplate + 4u, std::span(body).first(words));
  mMemory.readPlaces(mTemplate + 4u, std::span(places).first(words));
  const OrderingTable table(mGuest, mPlace.ot);
  Core &core = mGuest.core();
  core.hostPackets.insertAfter(
      core,
      table.root(),
      table.hostSlot(projected->bucket),
      {std::span<const std::uint32_t>(body).first(words), std::span<const psx::gte::WordPlace>(places).first(words)},
      *mHostSite);
}

RoundBars::Run RoundBars::projectableRun(const Vec3 &base, const Vec3 &axis, double length, double radius) const {
  psx::cpu::Gte &gte = mGuest.core().gte();
  const GteFrame frame = GteFrame::read(gte);
  const auto toView = [&frame](const Vec3 &v) {
    return Vec3{math::dot(frame.rotation[0], v), math::dot(frame.rotation[1], v), math::dot(frame.rotation[2], v)};
  };
  const Vec3 start = math::add(toView(base), frame.translation);
  const Vec3 run = toView(axis);
  const double focal = gte.readControl(psx::gte::kH) & 0xFFFFu;
  Run out{.from = 0.0, .to = length};
  // Keeps the run where a plane through the eye, `plane` its inward normal, is `least` or more away.
  const auto clip = [&](const Vec3 &plane, double least) {
    const double at = math::dot(plane, start) - least;
    const double per = math::dot(plane, run);
    if (std::abs(per) < 1e-9) {
      out.to = at < 0.0 ? 0.0 : out.to;
    } else if (per > 0.0) {
      out.from = std::max(out.from, -at / per);
    } else {
      out.to = std::min(out.to, -at / per);
    }
  };
  clip({0.0, 0.0, 1.0}, focal / 2.0 + radius + 1.0);
  const std::array<double, 2> centre{static_cast<std::int32_t>(gte.readControl(psx::gte::kOfx)) / 65536.0,
                                     static_cast<std::int32_t>(gte.readControl(psx::gte::kOfy)) / 65536.0};
  for (std::size_t k = 0; k < centre.size(); ++k) {
    for (const double side : {-1.0, 1.0}) {
      Vec3 plane{0.0, 0.0, kScreenReach - side * centre.at(k)};
      plane.at(k) = -side * focal;
      clip(plane, radius * math::length(plane));
    }
  }
  return out;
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
  const Run projects = projectableRun(base, axis, length, radius);
  for (double piece = 0.0; piece < length; piece += step) {
    const double pieceEnd = std::min(length, piece + step);
    const double from = std::max(piece, projects.from);
    const double to = std::min(pieceEnd, projects.to);
    if (from >= to) {
      continue;
    }
    const auto along = [&](double at) {
      return span.t0 + (span.t1 - span.t0) * (at - piece) / (pieceEnd - piece);
    };
    const auto lightAt = [&](double at) {
      return span.light[0] + ((span.light[1] - span.light[0]) * at / length);
    };
    const double l0 = lightAt(from);
    const double l1 = lightAt(to);
    const double t0 = along(from);
    const double t1 = along(to);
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
      hold(art,
           {math::add(near, around(a0)),
            math::add(near, around(a1)),
            math::add(far, around(a0)),
            math::add(far, around(a1))},
           {{{s0, t0}, {s1, t0}, {s0, t1}, {s1, t1}}},
           {l0 * RoundSides::light(a0),
            l0 * RoundSides::light(a1),
            l1 * RoundSides::light(a0),
            l1 * RoundSides::light(a1)});
    }
  }
  if (capped) {
    cap(art, math::add(base, math::scale(axis, length)), axis, radius);
  }
}

void RoundBars::cap(const BarArt &art, const Vec3 &end, const Vec3 &axis, double radius) const {
  const Vec3 toEye = math::subtract(mEye, end);
  const Vec3 toward = math::subtract(toEye, math::scale(axis, math::dot(toEye, axis)));
  if (math::dot(toEye, axis) <= 0.0) {
    return;
  }
  const Vec3 front = math::length(toward) < 1e-6 ? math::normalised(math::cross(axis, Vec3{axis[1], axis[2], -axis[0]}))
                                                 : math::normalised(toward);
  const Vec3 side = math::cross(front, axis);
  const auto around = [&](double a) {
    return math::add(math::scale(front, radius * std::cos(a)), math::scale(side, radius * std::sin(a)));
  };
  const auto edge = [&](int j) {
    return RoundSides::edge(j, sides);
  };
  // A fan of quads from the centre, two sides each, lit as the cap turns from the eye.
  const double capLight = RoundSides::light(std::acos(std::clamp(math::dot(axis, math::normalised(toEye)), -1.0, 1.0)));
  const auto st = [](double a) {
    return std::array<double, 2>{RoundSides::across(a), 0.5 + 0.5 * std::cos(a)};
  };
  for (int j = 0; j < sides; j += 2) {
    hold(art,
         {end,
          math::add(end, around(edge(j))),
          math::add(end, around(edge(j + 2))),
          math::add(end, around(edge(j + 1)))},
         {{{0.5, 0.5}, st(edge(j)), st(edge(j + 2)), st(edge(j + 1))}},
         {capLight, capLight, capLight, capLight});
  }
}

void RoundBars::path(
    const BarArt &art, const BarSpan &span, std::span<const Vec3> points, double radius, PathEnd end) const {
  const std::size_t n = points.size();
  if (n < 2u) {
    return;
  }
  const auto point = [&](std::ptrdiff_t i) -> const Vec3 & {
    const auto count = static_cast<std::ptrdiff_t>(n);
    return points[static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(i, 0, count - 1))];
  };
  // Each section's frame: along the path, and two directions round it carried from the section before.
  std::vector<std::array<Vec3, 2>> round(n);
  Vec3 carried{};
  for (std::size_t i = 0; i < n; ++i) {
    const auto at = static_cast<std::ptrdiff_t>(i);
    const Vec3 along = math::normalised(math::subtract(point(at + 1), point(at - 1)));
    if (i == 0u) {
      const Vec3 bend = math::cross(math::subtract(point(at + 1), point(at)), math::subtract(point(at - 1), point(at)));
      carried = math::length(bend) > 1e-6
                    ? math::normalised(bend)
                    : math::normalised(
                          math::cross(along, std::abs(along[1]) < 0.9 ? Vec3{0.0, 1.0, 0.0} : Vec3{1.0, 0.0, 0.0}));
    }
    carried = math::normalised(math::subtract(carried, math::scale(along, math::dot(carried, along))));
    round[i] = {carried, math::cross(along, carried)};
  }
  // A corner's light from its normal: full facing the eye, kEdgeShade side-on.
  const auto lit = [&](const Vec3 &at, const Vec3 &normal) {
    const Vec3 toEye = math::normalised(math::subtract(mEye, at));
    return RoundSides::light(std::acos(std::clamp(math::dot(normal, toEye), -1.0, 1.0)));
  };
  // The sides between two sections, each at a point with its frame and its share t along the art.
  struct Section {
    Vec3 at;
    std::array<Vec3, 2> round;
    double t = 0.0;
  };
  const auto sectionAt = [&](std::size_t i, std::size_t k, double u, double t) {
    const auto lerp = [&](std::size_t r) {
      return math::normalised(math::lerp(round[i][r], round[k][r], u));
    };
    return Section{.at = math::lerp(points[i], points[k], u), .round = {lerp(0), lerp(1)}, .t = t};
  };
  const auto sides = [&](const Section &from, const Section &to) {
    const auto rimOf = [&](const Section &s, int j) {
      const double a = RoundSides::edge(j, this->sides);
      return math::add(math::scale(s.round[0], std::cos(a)), math::scale(s.round[1], std::sin(a)));
    };
    for (int j = 0; j < this->sides; ++j) {
      const std::array<Vec3, 4> normal{rimOf(from, j), rimOf(from, j + 1), rimOf(to, j), rimOf(to, j + 1)};
      const Vec3 out = math::normalised(math::add(math::add(normal[0], normal[1]), math::add(normal[2], normal[3])));
      const Vec3 middle = math::add(math::scale(math::add(from.at, to.at), 0.5), math::scale(out, radius));
      if (math::dot(out, math::subtract(mEye, middle)) <= 0.0) {
        continue;
      }
      // Across the art over the half facing the eye, as tube() wraps it.
      const Vec3 along = math::normalised(math::subtract(to.at, from.at));
      const auto across = [&](const Vec3 &at, const Vec3 &n) {
        Vec3 front = math::subtract(mEye, at);
        front = math::normalised(math::subtract(front, math::scale(along, math::dot(front, along))));
        const double a = std::atan2(math::dot(n, math::cross(front, along)), math::dot(n, front));
        return span.s0 + (span.s1 - span.s0) * RoundSides::across(a);
      };
      const double s0 = across(from.at, normal[0]);
      const double s1 = across(from.at, normal[1]);
      const double s2 = across(to.at, normal[2]);
      const double s3 = across(to.at, normal[3]);
      const double t0 = span.t0 + (span.t1 - span.t0) * from.t;
      const double t1 = span.t0 + (span.t1 - span.t0) * to.t;
      const std::array<Vec3, 4> at{math::add(from.at, math::scale(normal[0], radius)),
                                   math::add(from.at, math::scale(normal[1], radius)),
                                   math::add(to.at, math::scale(normal[2], radius)),
                                   math::add(to.at, math::scale(normal[3], radius))};
      hold(art,
           at,
           {{{s0, t0}, {s1, t0}, {s2, t1}, {s3, t1}}},
           {lit(at[0], normal[0]), lit(at[1], normal[1]), lit(at[2], normal[2]), lit(at[3], normal[3])});
    }
  };
  // Each run whole on the art, or the art again every span.repeat units along the path.
  double along = 0.0;
  for (std::size_t i = 0; i + 1u < n; ++i) {
    const std::size_t k = i + 1u;
    const double reach = math::length(math::subtract(points[k], points[i]));
    if (span.repeat <= 0.0) {
      sides(sectionAt(i, k, 0.0, 0.0), sectionAt(i, k, 1.0, 1.0));
      continue;
    }
    double u = 0.0;
    while (u < 1.0 && reach > 1e-6) {
      const double t = std::fmod(along, span.repeat) / span.repeat;
      const double step = std::min(1.0 - u, (1.0 - t) * span.repeat / reach);
      sides(sectionAt(i, k, u, t), sectionAt(i, k, u + step, t + step * reach / span.repeat));
      u += step;
      along += step * reach;
    }
  }
  if (end == PathEnd::Capped) {
    cap(art, points[n - 1u], math::normalised(math::subtract(points[n - 1u], points[n - 2u])), radius);
  }
}

void RoundBars::face(const BarArt &art, const std::array<Vec3, 4> &at, const std::array<double, 4> &light) const {
  hold(art, at, {{{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}, {1.0, 1.0}}}, light);
}

bool RoundBars::flush() const {
  std::vector<Face> faces;
  faces.swap(mHeld);
  if (mHostSite && !hostFits(static_cast<int>(faces.size()))) {
    return false;
  }
  // Host packets draw in the order inserted, the guest's pool the reverse.
  std::ranges::sort(faces, [host = mHostSite.has_value()](const Face &a, const Face &b) {
    return host ? a.depth > b.depth : a.depth < b.depth;
  });
  for (const Face &face : faces) {
    quad(face);
  }
  return true;
}

} // namespace tomba::render

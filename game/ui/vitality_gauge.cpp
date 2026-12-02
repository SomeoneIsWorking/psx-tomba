// game/ui/vitality_gauge.cpp — VitalityGauge. See vitality_gauge.h.
#include "vitality_gauge.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "gp0_primitive_decode.h"
#include "projected_vertex.h"
#include "ui/text_fonts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

namespace tomba {
namespace {

// No guest site placed these vertices: they are exact, so the record does not weld them.
constexpr std::uint32_t kSite = 0;
constexpr std::uint32_t kKseg0 = 0x80000000u;
constexpr std::size_t kQuadWords = 9;
constexpr std::uint16_t kPartPage = 0x0006;
constexpr std::uint16_t kFullClut = 0xB2DF;
constexpr std::uint16_t kEmptyClut = 0xB31F;
// The digit sprites: 16x16 cells, digit n at u 16n.
constexpr std::uint32_t kDigitSprite = 0x65u;
constexpr int kDigitCell = 16;
constexpr std::uint32_t kDigitSize = (16u << 16u) | 16u;
// The gauge's semi-transparent pieces are drawn under this draw mode: page 6, B/2+F/2.
constexpr std::uint32_t kPartMode = 0xE1000006u;

// The art's shapes about the ring's centre, in native pixels.
constexpr double kRingOuter = 23.5;
constexpr double kDiscOuter = 9.35; // where the ring starts
constexpr double kSegmentInner = 11.0;
constexpr double kSegmentOuter = 22.0;

struct Colour {
  double r, g, b;
};
// Bands of a piece's colour downwards: each from `below` rows under the centre.
struct Band {
  double below;
  Colour colour;
};
constexpr std::array<Band, 3> kRingBands{{{-99.0, {0, 0, 248}}, {7.0, {0, 0, 192}}, {11.0, {0, 0, 136}}}};
constexpr std::array<Band, 3> kDiscBands{{{-99.0, {0, 232, 8}}, {4.0, {0, 176, 8}}, {6.0, {0, 128, 8}}}};
// A full segment's colour by radius, at the middle of each of the art's rings.
struct Stop {
  double radius;
  Colour colour;
};
constexpr std::array<Stop, 8> kFullStops{{{11.0, {240, 192, 232}},
                                          {12.55, {240, 192, 232}},
                                          {14.9, {248, 152, 248}},
                                          {16.5, {240, 112, 184}},
                                          {18.15, {240, 72, 120}},
                                          {19.65, {240, 32, 56}},
                                          {21.15, {240, 0, 0}},
                                          {22.0, {240, 0, 0}}}};
constexpr Colour kEmpty{0, 0, 8};
// The dividers between segments are straight bars: degrees each sector leaves at an axis, a diagonal and the
// horizontal, measured at the segments' middle radius.
constexpr double kVerticalGap = 3.0;
constexpr double kDiagonalGap = 5.0;
constexpr double kHorizontalGap = 4.0;
constexpr double kGapRadius = (kSegmentInner + kSegmentOuter) / 2.0;
constexpr double kSector = 45.0;
// The arcs' finest step, degrees.
constexpr double kArcStep = 3.75;

struct Point {
  double x, y;
};
// Radii about the gauge's centre: inner 0 for a disc.
struct Radii {
  double inner, outer;
};

// One FT4 of the gauge: its packet, screen bounds as written, CLUT, page, and whether u runs right to left.
struct Part {
  std::uint32_t packet = 0;
  bool semi = false;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  std::uint16_t clut = 0;
  std::uint16_t page = 0;
  bool mirrored = false;
  std::array<std::uint32_t, kQuadWords> words{};

  [[nodiscard]] int width() const {
    return x1 - x0;
  }
  [[nodiscard]] int height() const {
    return y1 - y0;
  }
};

std::int16_t low(std::uint32_t word) {
  return static_cast<std::int16_t>(word & 0xFFFFu);
}
std::int16_t high(std::uint32_t word) {
  return static_cast<std::int16_t>(word >> 16u);
}

std::optional<Part> partAt(Core &core, std::uint32_t packet) {
  if (core.mem_r8(packet + 3u) != kQuadWords) {
    return std::nullopt;
  }
  Part part{.packet = packet};
  for (std::size_t w = 0; w < kQuadWords; ++w) {
    part.words[w] = core.mem_r32(packet + 4u + static_cast<std::uint32_t>(w) * 4u);
  }
  const std::uint32_t code = part.words[0] >> 24u;
  if ((code & 0xFCu) != 0x2Cu) {
    return std::nullopt;
  }
  part.semi = (code & 2u) != 0u;
  part.clut = static_cast<std::uint16_t>(part.words[2] >> 16u);
  part.page = static_cast<std::uint16_t>(part.words[4] >> 16u);
  part.x0 = part.y0 = 0x7FFF;
  part.x1 = part.y1 = -0x8000;
  for (const std::size_t xy : {1u, 3u, 5u, 7u}) {
    part.x0 = std::min<int>(part.x0, low(part.words[xy]));
    part.x1 = std::max<int>(part.x1, low(part.words[xy]));
    part.y0 = std::min<int>(part.y0, high(part.words[xy]));
    part.y1 = std::max<int>(part.y1, high(part.words[xy]));
  }
  part.mirrored = ((part.words[2] & 0xFFu) > (part.words[4] & 0xFFu)) == (low(part.words[1]) < low(part.words[3]));
  return part;
}

// The mirrored half drawn from the column after the one its partner ends on, the texel it shared dropped: retail
// draws that column twice, blending a semi-transparent half's over its partner's.
std::array<std::uint32_t, kQuadWords> unshared(const Part &part) {
  std::array<std::uint32_t, kQuadWords> words = part.words;
  for (const std::size_t xy : {1u, 3u, 5u, 7u}) {
    if (low(words[xy]) != part.x0) {
      continue;
    }
    words[xy] = (words[xy] & 0xFFFF0000u) | static_cast<std::uint16_t>(part.x0 + 1);
    words[xy + 1] = (words[xy + 1] & 0xFFFFFF00u) | ((words[xy + 1] - 1u) & 0xFFu);
  }
  return words;
}

std::uint32_t rgb(const Colour &c) {
  const auto channel = [](double v) {
    return static_cast<std::uint32_t>(std::clamp(std::lround(v), 0L, 255L));
  };
  return channel(c.r) | (channel(c.g) << 8u) | (channel(c.b) << 16u);
}

Colour mix(const Colour &a, const Colour &b, double t) {
  return {a.r + ((b.r - a.r) * t), a.g + ((b.g - a.g) * t), a.b + ((b.b - a.b) * t)};
}

Colour fullAt(double radius) {
  for (std::size_t s = 1; s < kFullStops.size(); ++s) {
    if (radius <= kFullStops[s].radius) {
      const Stop &a = kFullStops[s - 1];
      const Stop &b = kFullStops[s];
      return mix(a.colour, b.colour, std::clamp((radius - a.radius) / (b.radius - a.radius), 0.0, 1.0));
    }
  }
  return kFullStops.back().colour;
}

// `polygon` (convex) where nx*x + ny*y <= c.
std::vector<Point> clip(const std::vector<Point> &polygon, double nx, double ny, double c) {
  std::vector<Point> kept;
  for (std::size_t i = 0; i < polygon.size(); ++i) {
    const Point &a = polygon[i];
    const Point &b = polygon[(i + 1) % polygon.size()];
    const double da = (nx * a.x) + (ny * a.y) - c;
    const double db = (nx * b.x) + (ny * b.y) - c;
    if (da <= 0.0) {
      kept.push_back(a);
    }
    if ((da < 0.0) != (db < 0.0) && da != db) {
      const double t = da / (da - db);
      kept.push_back({a.x + ((b.x - a.x) * t), a.y + ((b.y - a.y) * t)});
    }
  }
  return kept;
}

struct Polar {
  double radius;
  double degrees;
};

Point polar(Point centre, Polar at) {
  const double a = at.degrees * std::numbers::pi / 180.0;
  return {centre.x + (at.radius * std::cos(a)), centre.y + (at.radius * std::sin(a))};
}

// Half the divider's width at `boundary` degrees, in native pixels.
double gapAt(double boundary) {
  const double folded = std::fmod(std::abs(boundary), 180.0);
  double degrees = kDiagonalGap;
  if (folded == 0.0) {
    degrees = kHorizontalGap;
  } else if (folded == 90.0) {
    degrees = kVerticalGap;
  }
  return kGapRadius * std::sin(degrees * std::numbers::pi / 180.0);
}

// Degrees a divider of half-width `gap` takes from its boundary at `radius`.
double gapDegrees(double gap, double radius) {
  return std::asin(gap / radius) * 180.0 / std::numbers::pi;
}

class Painter {
public:
  // Shapes drawn before the packet at `node` in the walk from `root`.
  struct Before {
    std::uint32_t root;
    std::uint32_t node;
  };
  Painter(Core &core, Before at) : core_(core), root_(at.root), node_(at.node) {}

  void mode() {
    core_.hostPackets.insertBefore(core_, root_, node_, psx::gpu::PacketBuffer<1>(std::array{kPartMode}).view(), kSite);
  }

  // The ring or disc `radii` on one side of the centre column, in `bands`, blended.
  void halfAnnulus(Point centre, Radii radii, bool left, std::span<const Band> bands) {
    const double inner = radii.inner;
    const double outer = radii.outer;
    for (int step = 0; step * kArcStep < 360.0; ++step) {
      const double a = step * kArcStep;
      std::vector<Point> cell{polar(centre, {outer, a}), polar(centre, {outer, a + kArcStep})};
      if (inner > 0.0) {
        cell.push_back(polar(centre, {inner, a + kArcStep}));
        cell.push_back(polar(centre, {inner, a}));
      } else {
        cell.push_back(centre);
      }
      cell = left ? clip(cell, 1.0, 0.0, centre.x) : clip(cell, -1.0, 0.0, -centre.x);
      for (std::size_t b = 0; b < bands.size() && cell.size() >= 3; ++b) {
        std::vector<Point> band = clip(cell, 0.0, -1.0, -(centre.y + bands[b].below));
        if (b + 1 < bands.size()) {
          band = clip(band, 0.0, 1.0, centre.y + bands[b + 1].below);
        }
        fan(band, 0x22u, [&bands, b](Point) {
          return bands[b].colour;
        });
      }
    }
  }

  // The segment of the sector from `start` degrees, full or empty.
  void segment(Point centre, double start, bool full) {
    const double fromGap = gapAt(start);
    const double toGap = gapAt(start + kSector);
    const int steps = static_cast<int>(
        std::ceil((kSector - gapDegrees(fromGap, kGapRadius) - gapDegrees(toGap, kGapRadius)) / kArcStep));
    // The arc at `radius` between the dividers' parallel edges, at `n` of `steps`.
    const auto at = [start, fromGap, toGap, steps](double radius, int n) {
      const double from = start + gapDegrees(fromGap, radius);
      const double to = start + kSector - gapDegrees(toGap, radius);
      return Polar{radius, from + ((to - from) * n / steps)};
    };
    const auto colour = [centre, full](Point p) {
      return full ? fullAt(std::hypot(p.x - centre.x, p.y - centre.y)) : kEmpty;
    };
    for (std::size_t s = 1; s < kFullStops.size(); ++s) {
      const double inner = full ? kFullStops[s - 1].radius : kSegmentInner;
      const double outer = full ? kFullStops[s].radius : kSegmentOuter;
      if (outer <= inner) {
        continue;
      }
      for (int n = 0; n < steps; ++n) {
        fan({polar(centre, at(inner, n)),
             polar(centre, at(outer, n)),
             polar(centre, at(outer, n + 1)),
             polar(centre, at(inner, n + 1))},
            0x30u,
            colour);
      }
      if (!full) {
        break;
      }
    }
  }

private:
  template <class ColourAt> void fan(const std::vector<Point> &polygon, std::uint32_t code, ColourAt colourAt) {
    for (std::size_t n = 1; n + 1 < polygon.size(); ++n) {
      const std::array<Point, 3> tri{polygon[0], polygon[n], polygon[n + 1]};
      if (code == 0x22u) {
        psx::gpu::PacketBuffer<4> packet;
        packet.store(0, rgb(colourAt(tri[0])) | (code << 24u));
        for (std::size_t v = 0; v < tri.size(); ++v) {
          packet.storeVertex(v + 1, vertex(tri[v]));
        }
        insert(packet.view());
        continue;
      }
      psx::gpu::PacketBuffer<6> packet;
      for (std::size_t v = 0; v < tri.size(); ++v) {
        packet.store(v * 2, rgb(colourAt(tri[v])) | (v == 0 ? code << 24u : 0u));
        packet.storeVertex((v * 2) + 1, vertex(tri[v]));
      }
      insert(packet.view());
    }
  }

  static psx::gte::ProjectedVertex vertex(Point p) {
    return psx::gte::ProjectedVertex::nearest({static_cast<float>(p.x), static_cast<float>(p.y), 0.0f, 0.0f, 0u});
  }

  void insert(psx::gpu::PacketView packet) {
    core_.hostPackets.insertBefore(core_, root_, node_, packet, kSite);
  }

  Core &core_;
  std::uint32_t root_;
  std::uint32_t node_;
};

void replaceWith(Core &core, std::uint32_t root, const Part &part, std::span<const std::uint32_t> words) {
  core.hostPackets.replace(core, root, part.packet | kKseg0, words);
}

// The gauge drawer's quads and its digit sprite, 0 when it drew none.
struct Drawn {
  std::vector<Part> parts;
  std::uint32_t digit = 0;
};

void vectorGauge(Core &core, std::uint32_t root, const Drawn &drawn, int dx) {
  const std::span<const Part> parts = drawn.parts;
  const std::uint32_t digit = drawn.digit;
  constexpr std::array<std::uint32_t, kQuadWords> kNothing{};
  // The ring's left half ends on the centre column; its centre row is its middle.
  const auto ring = std::ranges::find_if(parts, [](const Part &part) {
    return part.semi && !part.mirrored && part.page == kPartPage && part.height() == 2 * part.width();
  });
  if (ring == parts.end()) {
    return;
  }
  const Point centre{ring->x1 - 0.5 + dx, (ring->y0 + ring->y1) / 2.0};
  for (const Part &part : parts) {
    if (part.page != kPartPage) {
      continue;
    }
    const bool left = !part.mirrored;
    Painter painter(core, {.root = root, .node = part.packet | kKseg0});
    if (part.semi && part.height() == 2 * part.width()) {
      painter.mode();
      painter.halfAnnulus(centre, {.inner = kDiscOuter, .outer = kRingOuter}, left, kRingBands);
    } else if (part.semi && 2 * part.height() == 3 * part.width()) {
      painter.mode();
      painter.halfAnnulus(centre, {.inner = 0.0, .outer = kDiscOuter}, left, kDiscBands);
    } else if (!part.semi && part.width() == part.height() && (part.clut == kFullClut || part.clut == kEmptyClut)) {
      const double mx = ((part.x0 + part.x1) / 2.0) + dx - centre.x;
      const double my = ((part.y0 + part.y1) / 2.0) - centre.y;
      const double angle = std::atan2(my, mx) * 180.0 / std::numbers::pi;
      painter.segment(centre, (std::floor(angle / kSector)) * kSector, part.clut == kFullClut);
    } else {
      continue;
    }
    replaceWith(core, root, part, kNothing);
  }
  if (digit != 0u) {
    const auto u = static_cast<int>(core.mem_r32(digit + 12u) & 0xFFu);
    sessionOf(&core).cropLayers.glyph(digit | kKseg0, text_fonts::digitFamily(u / kDigitCell));
  }
}

} // namespace

void VitalityGauge::finish(Core &core, std::uint32_t walkRoot, psx::present::HudElementPackets element, int dx) {
  using psx::present::hud_anchor_detail::kRam;
  using psx::present::hud_anchor_detail::packetEnd;
  Drawn drawn;
  for (std::uint32_t packet = element.first & kRam; packet < (element.end & kRam); packet = packetEnd(core, packet)) {
    if (const std::optional<Part> part = partAt(core, packet)) {
      drawn.parts.push_back(*part);
    } else if (core.mem_r8(packet + 3u) == 4u && (core.mem_r32(packet + 4u) >> 24u) == kDigitSprite &&
               core.mem_r32(packet + 16u) == kDigitSize) {
      drawn.digit = packet;
    }
  }
  if (ModSettings::vectorHud()) {
    vectorGauge(core, walkRoot, drawn, dx);
    return;
  }
  for (const Part &part : drawn.parts) {
    if (part.semi && part.mirrored) {
      replaceWith(core, walkRoot, part, unshared(part));
    }
  }
}

} // namespace tomba

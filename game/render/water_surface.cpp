// game/render/water_surface.cpp — WaterSurface. See water_surface.h.
#include "water_surface.h"

#include "core.h"
#include "frame/image_residency.h"
#include "gp0_primitive_decode.h"
#include "guest_ordering_table.h"
#include "overlay_ground_gt3gt4.h"
#include "view_clip.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace tomba::render {
namespace {

// Open water swells under the caustic layer, foam swells at its own strength, a fall flows down its records.
enum class Kind : std::uint8_t { Water, Foam, Fall };

struct Surface {
  std::string_view image;
  std::uint32_t code; // resident while `image` holds it
  std::uint16_t clut;
  std::uint16_t page;
  Kind kind;
};
// tomba2-decomp docs/notes/water-surfaces.md: A00's sea, the town's upper pool, the waterfall and its foam.
constexpr std::array kSurfaces{
    Surface{.image = "A00",
            .code = OverlayGroundGt3Gt4::kEntityLoop,
            .clut = 0x3AFFu,
            .page = 0x002Fu,
            .kind = Kind::Water},
    Surface{.image = "A00",
            .code = OverlayGroundGt3Gt4::kEntityLoop,
            .clut = 0x38FFu,
            .page = 0x002Fu,
            .kind = Kind::Water},
    Surface{
        .image = "A00", .code = OverlayGroundGt3Gt4::kEntityLoop, .clut = 0x3ABFu, .page = 0x002Fu, .kind = Kind::Fall},
    Surface{
        .image = "A00", .code = OverlayGroundGt3Gt4::kEntityLoop, .clut = 0x34BFu, .page = 0x002Fu, .kind = Kind::Foam},
};

const Surface *surfaceOf(const psx::present::EmitMemory &memory, std::uint32_t record) {
  const std::uint16_t clut = memory.mem_r16(record + 10u);
  const std::uint16_t page = memory.mem_r16(record + 14u);
  const auto found = std::ranges::find_if(kSurfaces, [&](const Surface &surface) {
    return surface.clut == clut && surface.page == page && imageHolds(memory.core(), surface.code, surface.image);
  });
  return found == kSurfaces.end() ? nullptr : &*found;
}

// Cells along each record edge: neighbours split a shared edge at the same points, so the lattice has no cracks.
constexpr int kCells = 8;
constexpr int kLatticeCorners = (kCells + 1) * (kCells + 1);

// A wave of the swell: world units, radians per world unit along x and z, and its period in frame ticks, a divisor
// of the u16 tick's wrap rounded so the phase carries over it.
struct Wave {
  double amplitude;
  double wavelength;
  double heading; // radians from +x toward +z
  double periodTicks;
};
// The shortest wavelength spans at least four of the largest records' cells (1156 units over kCells).
constexpr std::array kWaves{
    Wave{.amplitude = 10.0, .wavelength = 1400.0, .heading = 0.35, .periodTicks = 180.0},
    Wave{.amplitude = 7.0, .wavelength = 900.0, .heading = 1.9, .periodTicks = 140.0},
    Wave{.amplitude = 5.0, .wavelength = 620.0, .heading = -1.1, .periodTicks = 110.0},
};
// Slope light: a corner's shade gains this times the swell's slope toward the light, which averages to none; the
// layers' shares leave it room under the additive blend's white.
constexpr double kSlopeLight = 6.0;
constexpr std::array<double, 2> kLightHeading{0.6, 0.8};
// The shade at which a record's water is whole; a corner fading to 0 pins the swell to the rim.
constexpr double kFullShade = 128.0;
// The two layers' shares of the record's shade: the record's own tile, and the caustic layer over it. Under 1 each, so
// the additive blend has room for the patterns to cross and the swell's light to show before it reaches white.
constexpr double kOwnShare = 0.7;
constexpr double kCausticShare = 0.35;
// The caustic layer: the record's tile again on a world square lattice of this side, about half the records' own
// scale, each square split into kCausticSplit x kCausticSplit cells that follow the swell, lifted this far above the
// record's layer. It drifts by whole lattices over the tick's wrap, so its offset carries over it.
constexpr double kCausticTile = 330.0;
constexpr int kCausticSplit = 4;
constexpr double kCausticLift = 3.0;
constexpr std::array<double, 2> kCausticDriftPerWrap{140.0, 50.0};
// A fall's two layers: its tile passes down the record this many times over the tick's wrap, whole numbers so the flow
// carries over it (one record every 30 and every 20 ticks); the fast layer at the caustic share, mirrored across the
// fall so its streaks cross the slow layer's.
constexpr double kFallRecordsPerWrap = 2184.0;
constexpr double kFallFastRecordsPerWrap = 3276.0;

// How a kind is drawn: its lattice's share of the record's shade, and whether it swells and carries caustics.
struct Style {
  double share;
  bool swells;
  bool caustics;
};
constexpr Style styleOf(Kind kind) {
  switch (kind) {
  case Kind::Water:
    return {.share = kOwnShare, .swells = true, .caustics = true};
  case Kind::Foam:
    return {.share = 1.0, .swells = true, .caustics = false};
  case Kind::Fall:
    break;
  }
  return {.share = kOwnShare, .swells = false, .caustics = false};
}

// GP0's quad bit: the caustic layer's triangles take the record's command without it.
constexpr std::uint32_t kQuadCommandBit = 0x08000000u;
constexpr double kTickWrap = 65536.0;

constexpr std::uint32_t kGt3Words = 9u;
constexpr std::uint32_t kGt4Words = 12u;

struct Swell {
  double height;
  double slopeLight; // the slope's share along kLightHeading
};

Swell swell(double x, double z, double ticks) {
  Swell out{0.0, 0.0};
  for (const Wave &wave : kWaves) {
    const double k = 2.0 * std::numbers::pi / wave.wavelength;
    const double kx = k * std::cos(wave.heading);
    const double kz = k * std::sin(wave.heading);
    const double omega = 2.0 * std::numbers::pi * std::round(kTickWrap / wave.periodTicks) / kTickWrap;
    const double phase = kx * x + kz * z - omega * ticks;
    out.height += wave.amplitude * std::sin(phase);
    out.slopeLight += wave.amplitude * std::cos(phase) * (kx * kLightHeading[0] + kz * kLightHeading[1]);
  }
  return out;
}

// A lattice corner as a packet carries it.
struct Corner {
  psx::gte::ProjectedVertex vertex;
  std::uint32_t rgb;
  std::uint32_t uv;
  bool valid;
};

// The packet sink of the record's own packet in guest memory.
class GuestPacket {
public:
  GuestPacket(const psx::present::EmitMemory &memory, std::uint32_t packet) : memory_(memory), packet_(packet) {}
  void store(std::size_t index, std::uint32_t word) const {
    memory_.mem_w32(packet_ + 4u + static_cast<std::uint32_t>(index * 4u), word);
  }
  void storeVertex(std::size_t index, const psx::gte::ProjectedVertex &vertex) const {
    memory_.storeVertex(packet_ + 4u + static_cast<std::uint32_t>(index * 4u), vertex);
  }

private:
  const psx::present::EmitMemory &memory_;
  std::uint32_t packet_;
};

class Lattice {
public:
  Lattice(const psx::present::EmitMemory &memory, const WaterSurface::Draw &draw, double ticks, Style style)
      : memory_(memory), core_(memory.core()), draw_(draw), style_(style),
        record_(OverlayGroundGt3Gt4::record(memory, draw.record, draw.quad)),
        projection_(ViewClip::Projection::read(core_.gte())), pose_(ViewClip::Pose::read(core_.gte())), ticks_(ticks) {
    const std::uint32_t head = memory.mem_r32(draw.packet + 4u);
    code_ = head & 0xFF000000u;
    clut_ = memory.mem_r32(draw.packet + 12u) & 0xFFFF0000u;
    page_ = memory.mem_r32(draw.packet + 24u) & 0xFFFF0000u;
    root_ = OrderingTable(memory, draw.ot).slot(OrderingTable::kFarthestBucket);
  }

  // A fall: two layers of the record's tile flowing down it.
  void fall() {
    flow(kFallRecordsPerWrap, style_.share, false);
    flow(kFallFastRecordsPerWrap, kCausticShare, true);
  }

  // One layer: the record's lattice with its tile carried down the record by the frame tick, the row where the tile
  // wraps split so each side samples its own end of the tile; `mirrored` reads the tile from the far side across.
  void flow(double recordsPerWrap, double share, bool mirrored) {
    // The record's axis that drops most in world Y is the flow; `downward` when its parameter grows down.
    const auto drop = [&](std::size_t from, std::size_t to) {
      return static_cast<double>(record_.corner[to].y - record_.corner[from].y);
    };
    const bool alongT = std::abs(drop(0, 2) + drop(1, 3)) >= std::abs(drop(0, 1) + drop(2, 3));
    const double fallDrop = alongT ? drop(0, 2) + drop(1, 3) : drop(0, 1) + drop(2, 3);
    const double lattices = ticks_ / kTickWrap * recordsPerWrap;
    const double phase = (fallDrop >= 0.0 ? 1.0 : -1.0) * (lattices - std::floor(lattices));
    const auto wrap = [](double f) {
      return f - std::floor(f);
    };
    // Row edges along the flow: the lattice's, and the seam where the carried tile wraps.
    std::vector<double> rows;
    for (int j = 0; j <= kCells; ++j) {
      rows.push_back(static_cast<double>(j) / kCells);
    }
    const double seam = wrap(phase);
    if (seam > 0.0) {
      rows.push_back(seam);
    }
    std::ranges::sort(rows);
    const auto weights = [&](double across, double along) {
      const double s = alongT ? across : along;
      const double t = alongT ? along : across;
      return std::array{(1.0 - s) * (1.0 - t), s * (1.0 - t), (1.0 - s) * t, s * t};
    };
    for (std::size_t r = 0; r + 1 < rows.size(); ++r) {
      const double from = rows[r];
      const double to = rows[r + 1];
      if (to <= from) {
        continue;
      }
      // The tile's place at the row's ends, read from the row's start so the seam's far side ends the tile.
      const double tileFrom = wrap(from - phase);
      const double tileTo = tileFrom + (to - from);
      std::array<Corner, kCells + 1> top{};
      std::array<Corner, kCells + 1> bottom{};
      for (int i = 0; i <= kCells; ++i) {
        const double across = static_cast<double>(i) / kCells;
        const Point a = point(weights(across, from));
        const Point b = point(weights(across, to));
        const double tileAcross = mirrored ? 1.0 - across : across;
        const Point ta = point(weights(tileAcross, tileFrom));
        const Point tb = point(weights(tileAcross, tileTo));
        top[static_cast<std::size_t>(i)] = place(a, ta.u, ta.v, share, 0.0);
        bottom[static_cast<std::size_t>(i)] = place(b, tb.u, tb.v, share, 0.0);
      }
      for (std::size_t i = 0; i < kCells; ++i) {
        // Packet order: corner 0 to 1 is s, 0 to 2 is t.
        if (alongT) {
          emit<kGt4Words>({&top[i], &top[i + 1], &bottom[i], &bottom[i + 1]});
        } else {
          emit<kGt4Words>({&top[i], &bottom[i], &top[i + 1], &bottom[i + 1]});
        }
      }
    }
  }

  // GT4: corner (i, j) i of the way from corner 0 to 1 and j from 0 to 2, in kCells steps.
  void quads() {
    std::array<Corner, kLatticeCorners> at{};
    for (int j = 0; j <= kCells; ++j) {
      const double t = static_cast<double>(j) / kCells;
      for (int i = 0; i <= kCells; ++i) {
        const double s = static_cast<double>(i) / kCells;
        at[index(i, j)] = corner({(1.0 - s) * (1.0 - t), s * (1.0 - t), (1.0 - s) * t, s * t});
      }
    }
    for (int j = 0; j < kCells; ++j) {
      for (int i = 0; i < kCells; ++i) {
        emit<kGt4Words>({&at[index(i, j)], &at[index(i + 1, j)], &at[index(i, j + 1)], &at[index(i + 1, j + 1)]});
      }
    }
  }

  // GT3: corner (i, j) i of the way from corner 0 to 1 and j from 0 to 2, i + j at most kCells.
  void triangles() {
    std::array<Corner, kLatticeCorners> at{};
    for (int j = 0; j <= kCells; ++j) {
      for (int i = 0; i + j <= kCells; ++i) {
        const double a = static_cast<double>(i) / kCells;
        const double b = static_cast<double>(j) / kCells;
        at[index(i, j)] = corner({static_cast<double>(kCells - i - j) / kCells, a, b, 0.0});
      }
    }
    for (int j = 0; j < kCells; ++j) {
      for (int i = 0; i + j < kCells; ++i) {
        emit<kGt3Words>({&at[index(i, j)], &at[index(i + 1, j)], &at[index(i, j + 1)]});
        if (i + j + 1 < kCells) {
          emit<kGt3Words>({&at[index(i + 1, j)], &at[index(i + 1, j + 1)], &at[index(i, j + 1)]});
        }
      }
    }
  }

  // The caustic layer: the drifting lattice's cells cut to the record's outline, each a fan of triangles after the
  // record's lattice in its slot.
  void caustics() {
    if (!style_.caustics || !ownPacketUsed_) {
      return;
    }
    const std::vector<Xz> shape = outline();
    double area = 0.0;
    Xz low = shape[0];
    Xz high = shape[0];
    for (std::size_t n = 0; n < shape.size(); ++n) {
      area += cross(shape[n], shape[(n + 1) % shape.size()]);
      for (std::size_t k = 0; k < 2; ++k) {
        low[k] = std::min(low[k], shape[n][k]);
        high[k] = std::max(high[k], shape[n][k]);
      }
    }
    const double winding = area < 0.0 ? -1.0 : 1.0;
    const auto [uMin, uMax] = tileSpan(0u);
    const auto [vMin, vMax] = tileSpan(8u);
    Xz origin{};
    for (std::size_t k = 0; k < 2; ++k) {
      const double lattices = ticks_ / kTickWrap * kCausticDriftPerWrap[k];
      origin[k] = kCausticTile * (lattices - std::floor(lattices));
    }
    constexpr double kCell = kCausticTile / kCausticSplit;
    const auto first = [&](std::size_t k) {
      return static_cast<int>(std::floor((low[k] - origin[k]) / kCell));
    };
    for (int j = first(1); origin[1] + (j * kCell) < high[1]; ++j) {
      for (int i = first(0); origin[0] + (i * kCell) < high[0]; ++i) {
        const double x0 = origin[0] + (i * kCell);
        const double z0 = origin[1] + (j * kCell);
        std::vector<Xz> piece{{x0, z0}, {x0 + kCell, z0}, {x0 + kCell, z0 + kCell}, {x0, z0 + kCell}};
        for (std::size_t n = 0; n < shape.size() && piece.size() >= 3; ++n) {
          piece = cut(piece, shape[n], shape[(n + 1) % shape.size()], winding);
        }
        if (piece.size() < 3) {
          continue;
        }
        // The lattice square the cell lies in, and each point's place in its tile.
        const double tileX = origin[0] + (std::floor(static_cast<double>(i) / kCausticSplit) * kCausticTile);
        const double tileZ = origin[1] + (std::floor(static_cast<double>(j) / kCausticSplit) * kCausticTile);
        std::vector<Corner> corners;
        corners.reserve(piece.size());
        for (const Xz &q : piece) {
          const double fu = std::clamp((q[0] - tileX) / kCausticTile, 0.0, 1.0);
          const double fv = std::clamp((q[1] - tileZ) / kCausticTile, 0.0, 1.0);
          corners.push_back(place(point(weightsAt(q)),
                                  uMin + (fu * (uMax - uMin)),
                                  vMin + (fv * (vMax - vMin)),
                                  kCausticShare,
                                  kCausticLift));
        }
        for (std::size_t n = 1; n + 1 < corners.size(); ++n) {
          emitHosted<kGt3Words>({&corners[0], &corners[n], &corners[n + 1]}, code_ & ~kQuadCommandBit);
        }
      }
    }
  }

private:
  static std::size_t index(int i, int j) {
    return static_cast<std::size_t>((j * (kCells + 1)) + i);
  }

  // The corners weighted in packet order; a weight of 0 adds an exact 0, so an edge's points are its two corners'.
  template <typename Field> [[nodiscard]] double blend(const std::array<double, 4> &weight, Field field) const {
    double sum = 0.0;
    for (std::size_t n = 0; n < static_cast<std::size_t>(record_.corners); ++n) {
      sum += weight[n] * field(record_.corner[n]);
    }
    return sum;
  }

  // A point of the record's surface at corner weights `weight`: its place, the record's tile UV and its shade.
  struct Point {
    double x, y, z, u, v;
    std::array<double, 3> rgb;
  };
  [[nodiscard]] Point point(const std::array<double, 4> &weight) const {
    using RecordCorner = OverlayGroundGt3Gt4::RecordCorner;
    const auto channel = [&](std::uint32_t shift) {
      return blend(weight, [shift](const RecordCorner &c) {
        return static_cast<double>((c.rgb >> shift) & 0xFFu);
      });
    };
    return {.x = blend(weight,
                       [](const RecordCorner &c) {
                         return static_cast<double>(c.x);
                       }),
            .y = blend(weight,
                       [](const RecordCorner &c) {
                         return static_cast<double>(c.y);
                       }),
            .z = blend(weight,
                       [](const RecordCorner &c) {
                         return static_cast<double>(c.z);
                       }),
            .u = blend(weight,
                       [](const RecordCorner &c) {
                         return static_cast<double>(c.uv & 0xFFu);
                       }),
            .v = blend(weight,
                       [](const RecordCorner &c) {
                         return static_cast<double>(c.uv >> 8u);
                       }),
            .rgb = {channel(0u), channel(8u), channel(16u)}};
  }

  [[nodiscard]] Corner corner(const std::array<double, 4> &weight) const {
    const Point p = point(weight);
    return place(p, p.u, p.v, style_.share, 0.0);
  }

  // `p` swelled and lifted `lift` toward -Y, sampling (u, v), its shade `share` of the record's lit by the slope.
  [[nodiscard]] Corner place(const Point &p, double u, double v, double share, double lift) const {
    const double pin = std::clamp((p.rgb[0] + p.rgb[1] + p.rgb[2]) / (3.0 * kFullShade), 0.0, 1.0);
    const Swell at = style_.swells ? swell(p.x, p.z, ticks_) : Swell{0.0, 0.0};
    const double light = share * (1.0 + kSlopeLight * at.slopeLight);

    // World Y points down: the swell rises toward -Y.
    std::array<ClipPoint, 1> placed{{{p.x, p.y - (at.height * pin) - lift, p.z, u, v, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}}};
    ViewClip::placeExact(pose_, placed);
    Corner out{};
    out.valid = placed[0].viewZ >= projection_.h / 2.0;
    const ViewClip::Screen screen = ViewClip::screen(projection_, placed[0]);
    out.vertex = psx::gte::ProjectedVertex::nearest(
        {static_cast<float>(screen.x), static_cast<float>(screen.y), static_cast<float>(placed[0].viewZ), 0.0f, 0u});
    const auto byte = [](double value) {
      return static_cast<std::uint32_t>(std::clamp(std::lround(value), 0L, 255L));
    };
    out.rgb = byte(p.rgb[0] * light) | (byte(p.rgb[1] * light) << 8u) | (byte(p.rgb[2] * light) << 16u);
    out.uv = byte(u) | (byte(v) << 8u);
    return out;
  }

  using Xz = std::array<double, 2>;
  [[nodiscard]] Xz cornerXz(std::size_t n) const {
    return {static_cast<double>(record_.corner[n].x), static_cast<double>(record_.corner[n].z)};
  }
  static double cross(const Xz &a, const Xz &b) {
    return (a[0] * b[1]) - (a[1] * b[0]);
  }
  static Xz sub(const Xz &a, const Xz &b) {
    return {a[0] - b[0], a[1] - b[1]};
  }

  // The record's outline in x, z, in order around it.
  [[nodiscard]] std::vector<Xz> outline() const {
    if (draw_.quad) {
      return {cornerXz(0), cornerXz(1), cornerXz(3), cornerXz(2)};
    }
    return {cornerXz(0), cornerXz(1), cornerXz(2)};
  }

  // The corner weights of the record's surface over (x, z): barycentric for a GT3, the bilinear map inverted for a GT4.
  [[nodiscard]] std::array<double, 4> weightsAt(const Xz &at) const {
    const Xz h = sub(at, cornerXz(0));
    const Xz e = sub(cornerXz(1), cornerXz(0));
    const Xz f = sub(cornerXz(2), cornerXz(0));
    if (!draw_.quad) {
      const double area = cross(e, f);
      const double a = std::clamp(cross(h, f) / area, 0.0, 1.0);
      const double b = std::clamp(cross(e, h) / area, 0.0, 1.0 - a);
      return {1.0 - a - b, a, b, 0.0};
    }
    // at = c0 + s e + t f + s t g.
    const Xz g = sub(sub(cornerXz(3), cornerXz(1)), f);
    const double k2 = cross(g, f);
    const double k1 = cross(e, f) + cross(h, g);
    const double k0 = cross(h, e);
    const auto sAt = [&](double t) {
      const double dx = e[0] + (g[0] * t);
      const double dz = e[1] + (g[1] * t);
      return std::abs(dx) > std::abs(dz) ? (h[0] - (f[0] * t)) / dx : (h[1] - (f[1] * t)) / dz;
    };
    constexpr double kSlack = 1e-6;
    double t = 0.0;
    if (std::abs(k2) < kSlack * std::abs(k1)) {
      t = -k0 / k1;
    } else {
      const double root = std::sqrt(std::max(0.0, (k1 * k1) - (4.0 * k0 * k2)));
      t = (-k1 - root) / (2.0 * k2);
      const double s = sAt(t);
      if (t < -kSlack || t > 1.0 + kSlack || s < -kSlack || s > 1.0 + kSlack) {
        t = (-k1 + root) / (2.0 * k2);
      }
    }
    const double s = std::clamp(sAt(t), 0.0, 1.0);
    t = std::clamp(t, 0.0, 1.0);
    return {(1.0 - s) * (1.0 - t), s * (1.0 - t), (1.0 - s) * t, s * t};
  }

  // The record's tile along u (`shift` 0) or v (8): the least and greatest of its corners'.
  [[nodiscard]] std::pair<double, double> tileSpan(std::uint32_t shift) const {
    double low = 255.0;
    double high = 0.0;
    for (std::size_t n = 0; n < static_cast<std::size_t>(record_.corners); ++n) {
      const double t = static_cast<double>((record_.corner[n].uv >> shift) & 0xFFu);
      low = std::min(low, t);
      high = std::max(high, t);
    }
    return {low, high};
  }

  // What of `piece` lies on the inner side of the outline edge a -> b.
  static std::vector<Xz> cut(const std::vector<Xz> &piece, const Xz &a, const Xz &b, double winding) {
    const auto side = [&](const Xz &p) {
      return winding * cross(sub(b, a), sub(p, a));
    };
    std::vector<Xz> out;
    for (std::size_t n = 0; n < piece.size(); ++n) {
      const Xz &p = piece[n];
      const Xz &q = piece[(n + 1) % piece.size()];
      const double sp = side(p);
      const double sq = side(q);
      if (sp >= 0.0) {
        out.push_back(p);
      }
      if ((sp >= 0.0) != (sq >= 0.0)) {
        const double t = sp / (sp - sq);
        out.push_back({p[0] + ((q[0] - p[0]) * t), p[1] + ((q[1] - p[1]) * t)});
      }
    }
    return out;
  }

  template <std::uint32_t Words, typename Sink>
  void fill(Sink &sink, const std::array<const Corner *, Words / 3> &corners, std::uint32_t code) const {
    for (std::size_t n = 0; n < corners.size(); ++n) {
      const Corner &c = *corners[n];
      const std::uint32_t attribute = n == 0 ? clut_ : n == 1 ? page_ : 0u;
      sink.store(n * 3, c.rgb | (n == 0 ? code : 0u));
      sink.storeVertex((n * 3) + 1, c.vertex);
      sink.store((n * 3) + 2, c.uv | attribute);
    }
  }

  template <std::size_t Count> static bool valid(const std::array<const Corner *, Count> &corners) {
    return std::ranges::all_of(corners, [](const Corner *c) {
      return c->valid;
    });
  }

  // A cell's packet: the record's own first, then each after it in the record's slot.
  template <std::uint32_t Words> void emit(const std::array<const Corner *, Words / 3> &corners) {
    if (ownPacketUsed_) {
      emitHosted<Words>(corners, code_);
      return;
    }
    if (!valid(corners)) {
      return;
    }
    GuestPacket own(memory_, draw_.packet);
    fill<Words>(own, corners, code_);
    ownPacketUsed_ = true;
  }

  // A packet after the record's in its slot.
  template <std::uint32_t Words>
  void emitHosted(const std::array<const Corner *, Words / 3> &corners, std::uint32_t code) {
    if (!valid(corners)) {
      return;
    }
    psx::gpu::PacketBuffer<Words> packet;
    fill<Words>(packet, corners, code);
    core_.hostPackets.insertAfter(core_, root_, draw_.packet, packet.view(), OverlayGroundGt3Gt4::kEntityLoop);
  }

  const psx::present::EmitMemory &memory_;
  Core &core_;
  const WaterSurface::Draw &draw_;
  Style style_;
  OverlayGroundGt3Gt4::Record record_;
  ViewClip::Projection projection_;
  ViewClip::Pose pose_;
  double ticks_;
  std::uint32_t code_ = 0;
  std::uint32_t clut_ = 0;
  std::uint32_t page_ = 0;
  std::uint32_t root_ = 0;
  bool ownPacketUsed_ = false;
};

} // namespace

bool WaterSurface::isSurface(const psx::present::EmitMemory &memory, std::uint32_t record) {
  return surfaceOf(memory, record) != nullptr;
}

void WaterSurface::draw(const psx::present::EmitMemory &memory, const Draw &draw) {
  const Kind kind = surfaceOf(memory, draw.record)->kind;
  Lattice lattice(memory, draw, clock_.ticks(memory.core()), styleOf(kind));
  if (kind == Kind::Fall && draw.quad) {
    lattice.fall();
  } else if (draw.quad) {
    lattice.quads();
  } else {
    lattice.triangles();
  }
  lattice.caustics();
}

} // namespace tomba::render

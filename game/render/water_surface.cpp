// game/render/water_surface.cpp — WaterSurface. See water_surface.h.
#include "water_surface.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "frame/image_residency.h"
#include "gp0_primitive_decode.h"
#include "guest_ordering_table.h"
#include "host_entry_words.h"
#include "overlay_ground_gt3gt4.h"
#include "player/actor_tomba.h"
#include "player/tomba_step.h"
#include "view_clip.h"
#include "world/area_entries.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace tomba::render {
namespace {

// Open water swells under the caustic layer, foam swells at its own strength, a fall flows down its records. An opaque
// lake swells at its own strength too: a caustic texel over it would replace the lake's, not add to it.
enum class Kind : std::uint8_t { Water, Foam, Opaque, Fall };

struct Surface {
  std::string_view image;
  std::uint32_t code; // resident while `image` holds it
  WaterSurface::Source source;
  std::uint16_t clut;
  std::uint16_t page;
  Kind kind;
};
constexpr std::uint32_t kA0LGroundGt4 = 0x8010AD40u;
constexpr std::uint32_t kA08FieldGt4 = 0x801411D8u;
// The unlit GT4 leaves of A06's scenery walker 0x8013CD34 and A0D's 0x80113628.
constexpr std::uint32_t kA06UnlitGt4 = 0x8013BD40u;
constexpr std::uint32_t kA0DUnlitGt4 = 0x801131B0u;
// tomba2-decomp docs/notes/water-surfaces.md: A00's sea, the town's upper pool, the waterfall and its foam; A08's
// water over its opaque rows; A0L's pool at world Y -901 (its row 490 records are the rock around it, plan 0075);
// A06's lake at Y -1280; A0D's opaque lake at Y -1024. A0E draws no lake surface: its row 244 records are the water-line
// rings around the arena's posts, and the lake is BackdropPlane's waterfall mirrored below the waterline (plan 0075).
constexpr std::array kSurfaces{
    Surface{.image = "A00",
            .code = OverlayGroundGt3Gt4::kEntityLoop,
            .source = WaterSurface::Source::Ground,
            .clut = 0x3AFFu,
            .page = 0x002Fu,
            .kind = Kind::Water},
    Surface{.image = "A00",
            .code = OverlayGroundGt3Gt4::kEntityLoop,
            .source = WaterSurface::Source::Ground,
            .clut = 0x38FFu,
            .page = 0x002Fu,
            .kind = Kind::Water},
    Surface{.image = "A00",
            .code = OverlayGroundGt3Gt4::kEntityLoop,
            .source = WaterSurface::Source::Ground,
            .clut = 0x3ABFu,
            .page = 0x002Fu,
            .kind = Kind::Fall},
    Surface{.image = "A00",
            .code = OverlayGroundGt3Gt4::kEntityLoop,
            .source = WaterSurface::Source::Ground,
            .clut = 0x34BFu,
            .page = 0x002Fu,
            .kind = Kind::Foam},
    Surface{.image = "A08",
            .code = kA08FieldGt4,
            .source = WaterSurface::Source::FieldObject,
            .clut = 0x7DEFu,
            .page = 0x0039u,
            .kind = Kind::Water},
    Surface{.image = "A08",
            .code = kA08FieldGt4,
            .source = WaterSurface::Source::FieldObject,
            .clut = 0x7E6Fu,
            .page = 0x0039u,
            .kind = Kind::Water},
    Surface{.image = "A0L",
            .code = kA0LGroundGt4,
            .source = WaterSurface::Source::Ground,
            .clut = 0x3DFFu,
            .page = 0x002Fu,
            .kind = Kind::Water},
    Surface{.image = "A06",
            .code = kA06UnlitGt4,
            .source = WaterSurface::Source::UnlitModel,
            .clut = 0x3DB3u,
            .page = 0x002Cu,
            .kind = Kind::Water},
    Surface{.image = "A0D",
            .code = kA0DUnlitGt4,
            .source = WaterSurface::Source::UnlitModel,
            .clut = 0x3EB3u,
            .page = 0x000Au,
            .kind = Kind::Opaque},
};

const Surface *surfaceOf(const psx::present::EmitMemory &memory, std::uint32_t record, WaterSurface::Source source) {
  const std::uint16_t clut = memory.mem_r16(record + 10u);
  const std::uint16_t page = memory.mem_r16(record + 14u);
  const auto found = std::ranges::find_if(kSurfaces, [&](const Surface &surface) {
    return surface.source == source && surface.clut == clut && surface.page == page &&
           imageHolds(memory.core(), surface.code, surface.image);
  });
  return found == kSurfaces.end() ? nullptr : &*found;
}

// The record as its packet draws it: a field-object pair scrolls the UVs into the packet (OverlayGt3Gt4::kA08Scroll),
// so each corner's UV is the packet's (GP0 GT3/GT4: corner n's UV in the low half of word 3 + 3n).
OverlayGroundGt3Gt4::Record drawnRecord(const psx::present::EmitMemory &memory, const WaterSurface::Draw &draw) {
  OverlayGroundGt3Gt4::Record record = OverlayGroundGt3Gt4::record(memory, draw.record, draw.quad);
  for (std::size_t n = 0; n < static_cast<std::size_t>(record.corners); ++n) {
    record.corner[n].uv = memory.mem_r16(draw.packet + 12u + static_cast<std::uint32_t>(n * 12u));
  }
  return record;
}

// The most cells along a record edge, and the world length of one: an edge takes the fewest cells, a power of two up
// to kCells, that are no longer, so neighbours split a shared edge at the same points and an edge half another's
// length meets every other of its points.
constexpr int kCells = 8;
constexpr int kLatticeCorners = (kCells + 1) * (kCells + 1);
constexpr double kCellLength = 1156.0 / kCells;
// The fewest native pixels a cell edge spans on screen before its edge's cells are halved: smaller cells add no swell
// one can see and cost a draw each where they overlap after snapping.
constexpr double kCellPixels = 8.0;

// A wave of the swell: world units, radians per world unit along x and z, and its period in frame ticks, a divisor
// of the u16 tick's wrap rounded so the phase carries over it.
struct Wave {
  double amplitude;
  double wavelength;
  double heading; // radians from +x toward +z
  double periodTicks;
};
// The shortest wavelength spans at least four cells.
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
// scale, over the record's cells cut at the lattice's lines, drawn this far nearer the eye than the record's layer
// along each point's view ray, so it covers no pixel the layer does not. It drifts by whole lattices over the tick's
// wrap, so its offset carries over it.
constexpr double kCausticTile = 330.0;
constexpr double kCausticLift = 3.0;
// Where the caustic tile spans fewer native pixels than twice this, the layer fades out (causticFade).
constexpr double kCausticFadePixels = 16.0;
constexpr std::array<double, 2> kCausticDriftPerWrap{140.0, 50.0};
// A fall's two layers: its tile passes down the record this many times over the tick's wrap, whole numbers so the flow
// carries over it (one record every 30 and every 20 ticks); the fast layer at the caustic share. Both read the tile at
// the same place across the fall: the tile's ragged edge is transparent, and read elsewhere across it holes the fall.
constexpr double kFallRecordsPerWrap = 2184.0;
constexpr double kFallFastRecordsPerWrap = 3276.0;

// Ripples (plan 0075 step 4): rings of this wavelength spreading this many world units a tick, fading by e each
// kRippleDecayTicks and each kRippleTrail units behind their front, kept kRippleTicks. Their amplitudes keep the slope
// light's gain near the waves'.
constexpr double kRippleWavelength = 120.0;
constexpr double kRippleSpeed = 5.0;
constexpr double kRippleDecayTicks = 40.0;
constexpr double kRippleTrail = 180.0;
constexpr std::uint16_t kRippleTicks = 120;
constexpr float kSplashAmplitude = 2.5F;
constexpr float kEntryAmplitude = 3.5F;
constexpr float kWakeAmplitude = 1.2F;
// While Tomba swims, a wake ripple each kWakeTicks he has moved. Ripples started on one tick within kSameSplash units
// (an area's splash is a node pair, tomba2-decomp hazard-falls.md, spawned as Tomba enters) are one, the larger.
constexpr std::uint16_t kWakeTicks = 10;
constexpr float kSameSplash = 64.0F;

// Effect nodes (tomba2-decomp fire.md): Spawn pool 0, its tag at +3 (an overlay row | 0x80, a MAIN row bare), +1 set
// while it is drawn, its world anchor at +0x2C/+0x30.
constexpr std::uint32_t kEffectNodes = 0x800ED8D8u;
constexpr std::uint32_t kEffectNodeBytes = 0x88u;
constexpr std::uint32_t kEffectNodeCount = 0x34u;
// Each splash area's splash kinds as node tags: the pair its Tomba_waterFall splash spawns (A00 0x8010CAEC 0x10D/0x107,
// A06 0x801147CC 0x704/0x709, A08 0x8011370C 0x909/0x90A, A0D 0x8010ACC0 MAIN 8, A0E 0x8010B4F4 0xF06/0xF0C).
struct SplashTags {
  std::uint32_t area;
  std::array<std::uint8_t, 2> tags;
};
constexpr std::array kSplashTags{SplashTags{0u, {0x8Du, 0x87u}},
                                 SplashTags{6u, {0x84u, 0x89u}},
                                 SplashTags{8u, {0x89u, 0x8Au}},
                                 SplashTags{13u, {0x08u, 0x08u}},
                                 SplashTags{14u, {0x86u, 0x8Cu}}};
// Tomba in the water (tomba2-decomp hazard-falls.md, collision-sectors.md): action modes 0x1D and 0x32 swim; a water
// floor without the suit enters hazard substate 3 (Tomba_hazardThrowBack, water kinds 2-3) or 4 (Tomba_waterFall).
constexpr std::uint8_t kActionModes = 1u;
constexpr std::uint8_t kHazardSubstates = 2u;
constexpr std::uint8_t kSwim = 0x1Du;
constexpr std::uint8_t kCarrySwim = 0x32u;
constexpr std::uint8_t kThrowBack = 3u;
constexpr std::uint8_t kWaterFall = 4u;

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
  case Kind::Opaque:
    return {.share = 1.0, .swells = true, .caustics = false};
  case Kind::Fall:
    break;
  }
  return {.share = kOwnShare, .swells = false, .caustics = false};
}

// GP0's quad bit: the caustic layer's pieces take the record's command with it for four corners, without for three.
constexpr std::uint32_t kQuadCommandBit = 0x08000000u;
constexpr double kTickWrap = 65536.0;

constexpr std::uint32_t kGt3Words = 9u;
constexpr std::uint32_t kGt4Words = 12u;

struct Swell {
  double height;
  double slopeLight; // the slope's share along kLightHeading
};

// A wave's numbers per world unit and per tick, and its slope's share along kLightHeading.
struct WaveTerm {
  double amplitude;
  double kx;
  double kz;
  double omega;
  double lightSlope;
};
const std::array<WaveTerm, kWaves.size()> &waveTerms() {
  static const std::array<WaveTerm, kWaves.size()> terms = [] {
    std::array<WaveTerm, kWaves.size()> out{};
    for (std::size_t n = 0; n < kWaves.size(); ++n) {
      const Wave &wave = kWaves[n];
      const double k = 2.0 * std::numbers::pi / wave.wavelength;
      const double kx = k * std::cos(wave.heading);
      const double kz = k * std::sin(wave.heading);
      out[n] = {.amplitude = wave.amplitude,
                .kx = kx,
                .kz = kz,
                .omega = 2.0 * std::numbers::pi * std::round(kTickWrap / wave.periodTicks) / kTickWrap,
                .lightSlope = (kx * kLightHeading[0]) + (kz * kLightHeading[1])};
    }
    return out;
  }();
  return terms;
}

// The swell at one tick: each wave's phase offset taken once.
class SwellAt {
public:
  explicit SwellAt(double ticks) {
    for (std::size_t n = 0; n < kWaves.size(); ++n) {
      shift_[n] = waveTerms()[n].omega * ticks;
    }
  }
  [[nodiscard]] Swell operator()(double x, double z) const {
    Swell out{0.0, 0.0};
    for (std::size_t n = 0; n < kWaves.size(); ++n) {
      const WaveTerm &wave = waveTerms()[n];
      const double phase = wave.kx * x + wave.kz * z - shift_[n];
      out.height += wave.amplitude * std::sin(phase);
      out.slopeLight += wave.amplitude * std::cos(phase) * wave.lightSlope;
    }
    return out;
  }

private:
  std::array<double, kWaves.size()> shift_{};
};

// The caustic lattice's corner on world x and z at `ticks`: it drifts by whole lattices over the tick's wrap.
std::array<double, 2> causticOrigin(double ticks) {
  std::array<double, 2> origin{};
  for (std::size_t k = 0; k < origin.size(); ++k) {
    const double lattices = ticks / kTickWrap * kCausticDriftPerWrap[k];
    origin[k] = kCausticTile * (lattices - std::floor(lattices));
  }
  return origin;
}

// The record's tile along u (`shift` 0) or v (8): the least and greatest of its corners'.
std::pair<double, double> tileSpan(const OverlayGroundGt3Gt4::Record &record, std::uint32_t shift) {
  double low = 255.0;
  double high = 0.0;
  for (std::size_t n = 0; n < static_cast<std::size_t>(record.corners); ++n) {
    const double t = static_cast<double>((record.corner[n].uv >> shift) & 0xFFu);
    low = std::min(low, t);
    high = std::max(high, t);
  }
  return {low, high};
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
        record_(drawnRecord(memory, draw)),
        projection_(ViewClip::Projection::read(core_.gte())), pose_(ViewClip::Pose::read(core_.gte())), ticks_(ticks),
        swellAt_(ticks) {
    const std::uint32_t head = memory.mem_r32(draw.packet + 4u);
    code_ = head & 0xFF000000u;
    clut_ = memory.mem_r32(draw.packet + 12u) & 0xFFFF0000u;
    page_ = memory.mem_r32(draw.packet + 24u) & 0xFFFF0000u;
    root_ = OrderingTable(memory, draw.ot).slot(OrderingTable::kFarthestBucket);
    std::array<std::uint32_t, kGt4Words> words{};
    const std::span<std::uint32_t> body = std::span(words).first(draw.quad ? kGt4Words : kGt3Words);
    for (std::size_t n = 0; n < body.size(); ++n) {
      body[n] = memory.mem_r32(draw.packet + 4u + static_cast<std::uint32_t>(n * 4u));
    }
    site_ = memory.placingSite(draw.packet + 4u, body);
    for (std::size_t n = 0; n < static_cast<std::size_t>(record_.corners); ++n) {
      const auto &c = record_.corner[n];
      std::array<ClipPoint, 1> placed{{{static_cast<double>(c.x),
                                        static_cast<double>(c.y),
                                        static_cast<double>(c.z),
                                        0.0,
                                        0.0,
                                        0.0,
                                        0.0,
                                        0.0,
                                        0.0,
                                        0.0,
                                        0.0}}};
      ViewClip::placeExact(pose_, placed);
      if (placed[0].viewZ >= projection_.h / 2.0) {
        screen_[n] = ViewClip::screen(projection_, placed[0]);
      }
      view_[n] = {placed[0].viewX, placed[0].viewY, placed[0].viewZ};
    }
    // World up (-Y) in view space.
    const lucent::rotation::Matrix3 &r = pose_.rotation;
    const double upLength = std::hypot(r[0][1], r[1][1], r[2][1]);
    up_ = {-r[0][1] / upLength, -r[1][1] / upLength, -r[2][1] / upLength};
  }

  // A fall drawn as a GT3: the record still, at its share.
  void still() {
    std::array<Corner, 3> c{};
    for (std::size_t n = 0; n < c.size(); ++n) {
      std::array<double, 4> weight{};
      weight.at(n) = 1.0;
      const Point p = point(weight);
      c.at(n) = place(p, p.u, p.v, style_.share);
    }
    emit<kGt3Words>({&c[0], &c[1], &c[2]});
  }

  // A fall: two layers of the record's tile flowing down it.
  void fall() {
    flow(kFallRecordsPerWrap, style_.share);
    flow(kFallFastRecordsPerWrap, kCausticShare);
  }

  // One layer: the record with its tile carried down it by the frame tick, split at the row where the tile wraps so
  // each side samples its own end of the tile. A fall does not swell, so its neighbours' edges are straight and it
  // needs no more pieces.
  void flow(double recordsPerWrap, double share) {
    // The record's axis that drops most in world Y is the flow; `downward` when its parameter grows down.
    const auto drop = [&](std::size_t from, std::size_t to) {
      return static_cast<double>(record_.corner[to].y - record_.corner[from].y);
    };
    const bool alongT = std::abs(drop(0, 2) + drop(1, 3)) >= std::abs(drop(0, 1) + drop(2, 3));
    const double fallDrop = alongT ? drop(0, 2) + drop(1, 3) : drop(0, 1) + drop(2, 3);
    const double lattices = ticks_ / kTickWrap * recordsPerWrap;
    const double phase = (fallDrop >= 0.0 ? 1.0 : -1.0) * (lattices - std::floor(lattices));
    const double seam = phase - std::floor(phase);
    const auto weights = [&](double across, double along) {
      const double s = alongT ? across : along;
      const double t = alongT ? along : across;
      return std::array{(1.0 - s) * (1.0 - t), s * (1.0 - t), (1.0 - s) * t, s * t};
    };
    const auto piece = [&](double from, double to) {
      // The tile's place along the piece, read from its start so the seam's far side ends the tile.
      const double tileFrom = (from - phase) - std::floor(from - phase);
      const auto corner = [&](double across, double along) {
        const Point p = point(weights(across, along));
        const Point tile = point(weights(across, tileFrom + (along - from)));
        return place(p, tile.u, tile.v, share);
      };
      const std::array<Corner, 4> c{corner(0.0, from), corner(1.0, from), corner(0.0, to), corner(1.0, to)};
      // Packet order: corner 0 to 1 is s, 0 to 2 is t.
      if (alongT) {
        emit<kGt4Words>({&c[0], &c[1], &c[2], &c[3]});
      } else {
        emit<kGt4Words>({&c[0], &c[2], &c[1], &c[3]});
      }
    };
    if (seam > 0.0) {
      piece(0.0, seam);
      piece(seam, 1.0);
    } else {
      piece(0.0, 1.0);
    }
  }

  // GT4: corner (i, j) i of the way from corner 0 to 1 and j from 0 to 2, each edge in its own cells.
  void quads() {
    const Edge top = edge(0, 1);
    const Edge bottom = edge(2, 3);
    const Edge left = edge(0, 2);
    const Edge right = edge(1, 3);
    const auto most = [](const Edge &a, const Edge &b) {
      const int cells = std::max(a.cells, b.cells);
      return Edge{.cells = cells,
                  .morph = std::max(a.cells == cells ? a.morph : 0.0, b.cells == cells ? b.morph : 0.0)};
    };
    const Edge alongS = most(top, bottom);
    const Edge alongT = most(left, right);
    const int across = alongS.cells;
    const int down = alongT.cells;
    for (int j = 0; j <= down; ++j) {
      const double t = static_cast<double>(j) / down;
      for (int i = 0; i <= across; ++i) {
        const double s = static_cast<double>(i) / across;
        surface(index(i, j), {(1.0 - s) * (1.0 - t), s * (1.0 - t), (1.0 - s) * t, s * t});
      }
    }
    exact_ = lits_;
    // The finest rows, then columns, toward the straight line between their neighbours as their edges shorten.
    for (int j = 1; j < down; j += 2) {
      for (int i = 0; i <= across; ++i) {
        lits_[index(i, j)] =
            mix(mid(exact_[index(i, j - 1)], exact_[index(i, j + 1)]), exact_[index(i, j)], alongT.morph);
      }
    }
    for (int i = 1; i < across; i += 2) {
      for (int j = 0; j <= down; ++j) {
        lits_[index(i, j)] = mix(mid(lits_[index(i - 1, j)], lits_[index(i + 1, j)]), lits_[index(i, j)], alongS.morph);
      }
    }
    edgeRow(top, across, [](int k) {
      return index(k, 0);
    });
    edgeRow(bottom, across, [down](int k) {
      return index(k, down);
    });
    edgeRow(left, down, [](int k) {
      return index(0, k);
    });
    edgeRow(right, down, [across](int k) {
      return index(across, k);
    });
    for (int j = 0; j <= down; ++j) {
      for (int i = 0; i <= across; ++i) {
        corners_[index(i, j)] = project(lits_[index(i, j)], ownShare(lits_[index(i, j)]));
      }
    }
    for (int j = 0; j < down; ++j) {
      for (int i = 0; i < across; ++i) {
        emit<kGt4Words>({&corners_[index(i, j)],
                         &corners_[index(i + 1, j)],
                         &corners_[index(i, j + 1)],
                         &corners_[index(i + 1, j + 1)]});
      }
    }
    if (!style_.caustics || !ownPacketUsed_) {
      return;
    }
    const Caustic caustic = this->caustic();
    for (int j = 0; j < down; ++j) {
      for (int i = 0; i < across; ++i) {
        causticCell(caustic, {index(i, j), index(i + 1, j), index(i + 1, j + 1), index(i, j + 1)});
      }
    }
  }

  // GT3: corner (i, j) i of the way from corner 0 to 1 and j from 0 to 2, i + j at most the edges' most cells.
  void triangles() {
    const std::array edges{edge(0, 1), edge(0, 2), edge(1, 2)};
    int cells = 1;
    double morph = 0.0;
    for (const Edge &e : edges) {
      cells = std::max(cells, e.cells);
    }
    for (const Edge &e : edges) {
      morph = std::max(morph, e.cells == cells ? e.morph : 0.0);
    }
    for (int j = 0; j <= cells; ++j) {
      for (int i = 0; i + j <= cells; ++i) {
        surface(index(i, j),
                {static_cast<double>(cells - i - j) / cells,
                 static_cast<double>(i) / cells,
                 static_cast<double>(j) / cells,
                 0.0});
      }
    }
    exact_ = lits_;
    // The finest points toward the straight line between their neighbours of the coarser lattice as the edges shorten.
    for (int j = 0; j <= cells; ++j) {
      for (int i = 0; i + j <= cells; ++i) {
        const bool oddI = (i % 2) == 1;
        const bool oddJ = (j % 2) == 1;
        if (!oddI && !oddJ) {
          continue;
        }
        const Lit coarse = oddI && oddJ ? mid(exact_[index(i + 1, j - 1)], exact_[index(i - 1, j + 1)])
                           : oddI       ? mid(exact_[index(i - 1, j)], exact_[index(i + 1, j)])
                                        : mid(exact_[index(i, j - 1)], exact_[index(i, j + 1)]);
        lits_[index(i, j)] = mix(coarse, exact_[index(i, j)], morph);
      }
    }
    edgeRow(edges[0], cells, [](int k) {
      return index(k, 0);
    });
    edgeRow(edges[1], cells, [](int k) {
      return index(0, k);
    });
    edgeRow(edges[2], cells, [cells](int k) {
      return index(cells - k, k);
    });
    for (int j = 0; j <= cells; ++j) {
      for (int i = 0; i + j <= cells; ++i) {
        corners_[index(i, j)] = project(lits_[index(i, j)], ownShare(lits_[index(i, j)]));
      }
    }
    // Each row's upright cells, and between them the inverted.
    const auto eachCell = [cells](auto visit) {
      for (int j = 0; j < cells; ++j) {
        for (int i = 0; i + j < cells; ++i) {
          visit(index(i, j), index(i + 1, j), index(i, j + 1));
          if (i + j + 1 < cells) {
            visit(index(i + 1, j), index(i + 1, j + 1), index(i, j + 1));
          }
        }
      }
    };
    eachCell([&](std::size_t a, std::size_t b, std::size_t c) {
      emit<kGt3Words>({&corners_[a], &corners_[b], &corners_[c]});
    });
    if (!style_.caustics || !ownPacketUsed_) {
      return;
    }
    const Caustic caustic = this->caustic();
    eachCell([&](std::size_t a, std::size_t b, std::size_t c) {
      causticCell(caustic, {a, b, c});
    });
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

  // A point of the surface as drawn: swelled and lit, before the view and the layers' shares; `caustic` the share of
  // kCausticShare the caustic layer keeps there.
  struct Lit {
    double x, y, z, u, v;
    std::array<double, 3> rgb;
    double caustic;
  };

  // `p` swelled, sampling (u, v), the record's shade lit by the slope.
  [[nodiscard]] Lit lit(const Point &p, double u, double v) const {
    const double pin = std::clamp((p.rgb[0] + p.rgb[1] + p.rgb[2]) / (3.0 * kFullShade), 0.0, 1.0);
    const Swell at = style_.swells ? swellAt_(p.x, p.z) : Swell{0.0, 0.0};
    const double light = 1.0 + kSlopeLight * at.slopeLight;
    // World Y points down: the swell rises toward -Y.
    return {.x = p.x,
            .y = p.y - (at.height * pin),
            .z = p.z,
            .u = u,
            .v = v,
            .rgb = {p.rgb[0] * light, p.rgb[1] * light, p.rgb[2] * light},
            .caustic = 0.0};
  }

  // `l` in view at `share` of its shade, drawn `toward` nearer the eye along its view ray: the same pixel, nearer in
  // depth.
  [[nodiscard]] Corner project(const Lit &l, double share, double toward = 0.0) const {
    std::array<ClipPoint, 1> placed{{{l.x, l.y, l.z, l.u, l.v, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}}};
    ViewClip::placeExact(pose_, placed);
    if (toward > 0.0) {
      ClipPoint &q = placed[0];
      const double scale = 1.0 - (toward / std::hypot(q.viewX, q.viewY, q.viewZ));
      q.viewX *= scale;
      q.viewY *= scale;
      q.viewZ *= scale;
    }
    Corner out{};
    out.valid = placed[0].viewZ >= projection_.h / 2.0;
    const ViewClip::Screen screen = ViewClip::screen(projection_, placed[0]);
    out.vertex = psx::gte::ProjectedVertex::nearest(
        {static_cast<float>(screen.x), static_cast<float>(screen.y), static_cast<float>(placed[0].viewZ), 0.0f, 0u});
    const auto byte = [](double value) {
      return static_cast<std::uint32_t>(std::clamp(std::lround(value), 0L, 255L));
    };
    out.rgb = byte(l.rgb[0] * share) | (byte(l.rgb[1] * share) << 8u) | (byte(l.rgb[2] * share) << 16u);
    out.uv = byte(l.u) | (byte(l.v) << 8u);
    return out;
  }

  [[nodiscard]] Corner place(const Point &p, double u, double v, double share) const {
    return project(lit(p, u, v), share);
  }

  // The caustic layer's share of kCausticShare at `l`: whole while its tile spans twice kCausticFadePixels on screen,
  // none from where it spans kCausticFadePixels, where its pattern is finer than the pixels.
  [[nodiscard]] double causticFade(const Lit &l) const {
    std::array<ClipPoint, 1> placed{{{l.x, l.y, l.z, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}}};
    ViewClip::placeExact(pose_, placed);
    if (placed[0].viewZ <= 0.0) {
      return 1.0;
    }
    const double pixels = kCausticTile * projection_.h / placed[0].viewZ;
    return std::clamp((pixels - kCausticFadePixels) / kCausticFadePixels, 0.0, 1.0);
  }

  // The record's own layer's share of its shade at `l`: with the caustic layer's faded part, so the two add up alike.
  [[nodiscard]] double ownShare(const Lit &l) const {
    return style_.share + (style_.caustics ? kCausticShare * (1.0 - l.caustic) : 0.0);
  }

  // A record edge's cells: kCellLength's count, halved while each cell would be shorter than kCellPixels on screen, or
  // than that across the surface as the eye's low angle flattens it (a far cell folds over its neighbours there); and
  // how far its finest points stand from the straight line between their neighbours toward their own places, growing
  // with the edge's length on screen from 0 where it gained them to 1 where the count stops being halved.
  struct Edge {
    int cells;
    double morph;
  };
  [[nodiscard]] Edge edge(std::size_t a, std::size_t b) const {
    const auto &from = record_.corner[a];
    const auto &to = record_.corner[b];
    const double length = std::hypot(
        static_cast<double>(to.x - from.x), static_cast<double>(to.y - from.y), static_cast<double>(to.z - from.z));
    int full = 1;
    while (full < kCells && full * kCellLength < length) {
      full *= 2;
    }
    if (!screen_[a] || !screen_[b]) {
      return {.cells = full, .morph = 1.0};
    }
    // The edge's length on screen, and its world length as the screen shortens the surface toward the eye at its
    // middle: a cell spans the lesser across its thinner side wherever the edge lies.
    const double along = std::hypot(screen_[a]->x - screen_[b]->x, screen_[a]->y - screen_[b]->y);
    std::array<double, 3> mid{};
    for (std::size_t i = 0; i < mid.size(); ++i) {
      mid[i] = (view_[a][i] + view_[b][i]) / 2.0;
    }
    const double distance = std::hypot(mid[0], mid[1], mid[2]);
    const double rise = std::abs((up_[0] * mid[0]) + (up_[1] * mid[1]) + (up_[2] * mid[2]));
    const double shortened = length * projection_.h / mid[2] * (rise / distance);
    const double pixels = std::min(along, shortened);
    const double level = std::log2(std::max(pixels / kCellPixels, 1.0));
    if (level >= std::log2(static_cast<double>(full))) {
      return {.cells = full, .morph = 1.0};
    }
    const int steps = static_cast<int>(std::ceil(level));
    if (steps == 0) {
      return {.cells = 1, .morph = 1.0};
    }
    return {.cells = 1 << steps, .morph = level - static_cast<double>(steps - 1)};
  }

  // Lattice corner `at` of the record's own layer at corner weights `weight`.
  void surface(std::size_t at, const std::array<double, 4> &weight) {
    const Point p = point(weight);
    lits_[at] = lit(p, p.u, p.v);
    if (style_.caustics) {
      lits_[at].caustic = causticFade(lits_[at]);
    }
  }

  static Lit mix(const Lit &a, const Lit &b, double f) {
    const auto at = [f](double x, double y) {
      return x + ((y - x) * f);
    };
    return {.x = at(a.x, b.x),
            .y = at(a.y, b.y),
            .z = at(a.z, b.z),
            .u = at(a.u, b.u),
            .v = at(a.v, b.v),
            .rgb = {at(a.rgb[0], b.rgb[0]), at(a.rgb[1], b.rgb[1]), at(a.rgb[2], b.rgb[2])},
            .caustic = at(a.caustic, b.caustic)};
  }
  static Lit mid(const Lit &a, const Lit &b) {
    return mix(a, b, 0.5);
  }

  // A record edge drawn in `cells` lattice steps (a multiple of its own): its own points morphed as `e` says, as the
  // neighbour sharing it draws them, and the lattice's others there merged into the own point before them, so the
  // cells along it fan from its points and no corner lies on the neighbour's side. `at(k)` is the edge's k-th lattice
  // corner.
  template <typename At> void edgeRow(const Edge &e, int cells, At at) {
    const int step = cells / e.cells;
    for (int k = 0; k <= cells; k += step) {
      const Lit &own = exact_[at(k)];
      const int n = k / step;
      lits_[at(k)] =
          (n % 2) == 1 && n < e.cells ? mix(mid(exact_[at(k - step)], exact_[at(k + step)]), own, e.morph) : own;
    }
    for (int k = 0; k <= cells; ++k) {
      const int off = k % step;
      if (off != 0) {
        lits_[at(k)] = lits_[at(k - off)];
      }
    }
  }

  using Xz = std::array<double, 2>;

  // The caustic lattice at this tick, and the record's tile it maps each square to.
  struct Caustic {
    Xz origin;
    std::pair<double, double> u;
    std::pair<double, double> v;
  };
  [[nodiscard]] Caustic caustic() const {
    return {.origin = causticOrigin(ticks_), .u = tileSpan(record_, 0u), .v = tileSpan(record_, 8u)};
  }

  // A convex piece of a cell, at most its three or four corners and one point per cut.
  struct Piece {
    std::array<Lit, 8> at;
    std::size_t size = 0;
  };

  // What of `piece` lies on the `keep` side (+1 at or above, -1 at or below) of world `axis` (0 x, 1 z) = `line`. A
  // point on an edge is found from the edge's ends in one order whichever way a piece runs along it, so the pieces on
  // both sides of an edge, in this cell or the next, meet at the same point.
  static Piece cut(const Piece &piece, std::size_t axis, double line, double keep) {
    const auto along = [axis](const Lit &l) {
      return axis == 0 ? l.x : l.z;
    };
    Piece out;
    for (std::size_t n = 0; n < piece.size; ++n) {
      const Lit &p = piece.at[n];
      const Lit &q = piece.at[(n + 1) % piece.size];
      const bool pIn = keep * (along(p) - line) >= 0.0;
      if (pIn) {
        out.at[out.size++] = p;
      }
      if (pIn != (keep * (along(q) - line) >= 0.0)) {
        const bool pFirst = p.x != q.x ? p.x < q.x : p.z < q.z;
        const Lit &a = pFirst ? p : q;
        const Lit &b = pFirst ? q : p;
        Lit m = mix(a, b, (line - along(a)) / (along(b) - along(a)));
        (axis == 0 ? m.x : m.z) = line;
        out.at[out.size++] = m;
      }
    }
    return out;
  }

  // The caustic lattice's line `n` along world `axis`.
  [[nodiscard]] static double causticLine(const Caustic &caustic, std::size_t axis, double n) {
    return caustic.origin[axis] + (n * kCausticTile);
  }

  // The caustic layer over one cell of the record's lattice (its corners in order around it): the cell as drawn cut at
  // the caustic lattice's lines, each piece the tile's part over it, after the record's lattice in its slot.
  void causticCell(const Caustic &caustic, std::initializer_list<std::size_t> cell) {
    if (std::ranges::none_of(cell, [this](std::size_t at) {
          return lits_[at].caustic > 0.0;
        })) {
      return;
    }
    Piece whole;
    Xz low{std::numeric_limits<double>::max(), std::numeric_limits<double>::max()};
    Xz high{std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest()};
    for (const std::size_t at : cell) {
      const Lit &l = lits_[at];
      whole.at[whole.size++] = l;
      low = {std::min(low[0], l.x), std::min(low[1], l.z)};
      high = {std::max(high[0], l.x), std::max(high[1], l.z)};
    }
    const auto first = [&](std::size_t k) {
      return std::floor((low[k] - caustic.origin[k]) / kCausticTile);
    };
    for (double tz = first(1); causticLine(caustic, 1, tz) < high[1]; ++tz) {
      const double z0 = causticLine(caustic, 1, tz);
      const double z1 = causticLine(caustic, 1, tz + 1.0);
      for (double tx = first(0); causticLine(caustic, 0, tx) < high[0]; ++tx) {
        const double x0 = causticLine(caustic, 0, tx);
        const double x1 = causticLine(caustic, 0, tx + 1.0);
        Piece piece = whole;
        if (low[0] < x0) {
          piece = cut(piece, 0, x0, 1.0);
        }
        if (high[0] > x1) {
          piece = cut(piece, 0, x1, -1.0);
        }
        if (low[1] < z0) {
          piece = cut(piece, 1, z0, 1.0);
        }
        if (high[1] > z1) {
          piece = cut(piece, 1, z1, -1.0);
        }
        if (piece.size < 3) {
          continue;
        }
        std::array<Corner, 8> corners{};
        for (std::size_t n = 0; n < piece.size; ++n) {
          Lit at = piece.at[n];
          const double fu = std::clamp((at.x - x0) / kCausticTile, 0.0, 1.0);
          const double fv = std::clamp((at.z - z0) / kCausticTile, 0.0, 1.0);
          at.u = caustic.u.first + (fu * (caustic.u.second - caustic.u.first));
          at.v = caustic.v.first + (fv * (caustic.v.second - caustic.v.first));
          corners[n] = project(at, kCausticShare * at.caustic, kCausticLift);
        }
        // The piece's fan from its first point, two triangles a quad: corners (n, 0, n + 1, n + 2).
        std::size_t n = 1;
        for (; n + 2 < piece.size; n += 2) {
          emitHosted<kGt4Words>({&corners[n], &corners[0], &corners[n + 1], &corners[n + 2]}, code_ | kQuadCommandBit);
        }
        if (n + 1 < piece.size) {
          emitHosted<kGt3Words>({&corners[0], &corners[n], &corners[n + 1]}, code_ & ~kQuadCommandBit);
        }
      }
    }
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
    core_.hostPackets.insertAfter(core_, root_, draw_.packet, packet.view(), site_);
  }

  const psx::present::EmitMemory &memory_;
  Core &core_;
  const WaterSurface::Draw &draw_;
  Style style_;
  OverlayGroundGt3Gt4::Record record_;
  ViewClip::Projection projection_;
  ViewClip::Pose pose_;
  double ticks_;
  SwellAt swellAt_;
  // The record's lattice corners, by index(i, j).
  std::array<Lit, kLatticeCorners> lits_{};
  std::array<Lit, kLatticeCorners> exact_{}; // lits_ before morphing
  // The record's corners on screen, none past the near limit.
  std::array<std::optional<ViewClip::Screen>, 4> screen_{};
  std::array<std::array<double, 3>, 4> view_{}; // the record's corners in view space
  std::array<double, 3> up_{};                  // world up in view space
  std::array<Corner, kLatticeCorners> corners_{};
  std::uint32_t code_ = 0;
  std::uint32_t clut_ = 0;
  std::uint32_t page_ = 0;
  std::uint32_t root_ = 0;
  std::uint32_t site_ = 0; // the draw site that placed the guest packet's vertices, the inserts' too
  bool ownPacketUsed_ = false;
};

// A quad's fourth corner may lie off its first three's plane by its whole-unit coordinates' rounding.
constexpr double kPlaneUnits = 1.0;

// The plane world Y = height + slopeX x + slopeZ z through three record corners; none for corners in a line or a plane
// too steep to be seen from above along it (a fall's face).
std::optional<psx::present::SurfacePlane> planeThrough(const OverlayGroundGt3Gt4::RecordCorner &a,
                                                       const OverlayGroundGt3Gt4::RecordCorner &b,
                                                       const OverlayGroundGt3Gt4::RecordCorner &c) {
  const double bx = b.x - a.x;
  const double bz = b.z - a.z;
  const double cx = c.x - a.x;
  const double cz = c.z - a.z;
  const double area = (bx * cz) - (bz * cx);
  if (std::abs(area) < 1.0) {
    return std::nullopt;
  }
  const double by = b.y - a.y;
  const double cy = c.y - a.y;
  const double slopeX = ((by * cz) - (bz * cy)) / area;
  const double slopeZ = ((bx * cy) - (by * cx)) / area;
  // Steeper than one unit of rise a unit across, the plane is a wall.
  if (std::hypot(slopeX, slopeZ) > 1.0) {
    return std::nullopt;
  }
  return psx::present::SurfacePlane{.height = static_cast<float>(a.y - (slopeX * a.x) - (slopeZ * a.z)),
                                    .slopeX = static_cast<float>(slopeX),
                                    .slopeZ = static_cast<float>(slopeZ)};
}

// The record's planes, a bent quad's one a triangle as the GPU splits it (packet corners 0, 1, 2 and 1, 2, 3); none
// when either stands too steep.
std::optional<psx::present::SurfacePolygon> planeOf(const OverlayGroundGt3Gt4::Record &record) {
  const auto &corner = record.corner;
  const std::optional<psx::present::SurfacePlane> first = planeThrough(corner[0], corner[1], corner[2]);
  if (!first) {
    return std::nullopt;
  }
  psx::present::SurfacePolygon polygon{.planes = {*first, *first}};
  if (record.corners == 4) {
    const auto &d = corner[3];
    if (std::abs(first->height + (first->slopeX * d.x) + (first->slopeZ * d.z) - d.y) > kPlaneUnits) {
      const std::optional<psx::present::SurfacePlane> second = planeThrough(corner[1], corner[2], corner[3]);
      if (!second) {
        return std::nullopt;
      }
      polygon.planes[1] = *second;
    }
  }
  return polygon;
}

// The swell, its light and the caustic layer at `ticks` for record.frag to shade level water with (plan 0075 Cost),
// under the scene camera.
psx::present::SurfaceScene surfaceScene(Core &core, double ticks) {
  const ViewClip::Projection projection = ViewClip::Projection::read(core.gte());
  const ViewClip::Pose pose = ViewClip::Pose::read(core.gte());
  psx::present::SurfaceScene scene;
  for (std::size_t r = 0; r < 3; ++r) {
    for (std::size_t c = 0; c < 3; ++c) {
      scene.view.rotation.at(r * 3 + c) = static_cast<float>(pose.rotation[r][c]);
    }
    scene.view.translation.at(r) = static_cast<float>(pose.translation.at(r));
  }
  scene.view.focal = static_cast<float>(projection.h);
  scene.view.centreX = static_cast<float>(projection.ofx);
  scene.view.centreY = static_cast<float>(projection.ofy);
  for (std::size_t n = 0; n < kWaves.size(); ++n) {
    const WaveTerm &wave = waveTerms()[n];
    scene.waves.at(n) = {static_cast<float>(wave.amplitude),
                         static_cast<float>(wave.kx),
                         static_cast<float>(wave.kz),
                         static_cast<float>(std::remainder(wave.omega * ticks, 2.0 * std::numbers::pi))};
  }
  scene.lightHeading = {static_cast<float>(kLightHeading[0]), static_cast<float>(kLightHeading[1])};
  scene.slopeLight = static_cast<float>(kSlopeLight);
  scene.fullShade = static_cast<float>(kFullShade);
  scene.causticTile = static_cast<float>(kCausticTile);
  const std::array<double, 2> origin = causticOrigin(ticks);
  scene.causticOrigin = {static_cast<float>(origin[0]), static_cast<float>(origin[1])};
  scene.causticFadePixels = static_cast<float>(kCausticFadePixels);
  scene.rippleShape = {static_cast<float>(2.0 * std::numbers::pi / kRippleWavelength),
                       static_cast<float>(kRippleSpeed),
                       static_cast<float>(1.0 / kRippleDecayTicks),
                       static_cast<float>(1.0 / kRippleTrail)};
  return scene;
}

} // namespace

bool WaterSurface::isSurface(const psx::present::EmitMemory &memory, std::uint32_t record, Source source) {
  return surfaceOf(memory, record, source) != nullptr;
}

bool WaterSurface::drawsUnderSceneCamera(const psx::present::EmitMemory &memory) {
  if (memory.hosted() || !ModSettings::betterWater() || sessionOf(&memory.core()).farGround.drawing()) {
    return false;
  }
  Core &core = memory.core();
  constexpr std::uint32_t kSceneCamera = 0x1F8000F8u;
  // Control register 4 holds RT33 alone, read back sign-extended.
  constexpr std::uint32_t kRt33 = 4u;
  for (std::uint32_t r = 0; r < 8u; ++r) {
    const std::uint32_t mask = r == kRt33 ? 0xFFFFu : 0xFFFFFFFFu;
    if (((core.gte().readControl(r) ^ memory.mem_r32(kSceneCamera + (r * 4u))) & mask) != 0u) {
      return false;
    }
  }
  return true;
}

void WaterSurface::draw(const psx::present::EmitMemory &memory, const Draw &draw, Source source) {
  const Kind kind = surfaceOf(memory, draw.record, source)->kind;
  if (kind != Kind::Fall) {
    const OverlayGroundGt3Gt4::Record record = drawnRecord(memory, draw);
    if (std::optional<psx::present::SurfacePolygon> plane = planeOf(record)) {
      const Style style = styleOf(kind);
      plane->ownShare = static_cast<float>(style.share);
      plane->causticShare = style.caustics ? static_cast<float>(kCausticShare) : 0.0f;
      const auto [u0, u1] = tileSpan(record, 0u);
      const auto [v0, v1] = tileSpan(record, 8u);
      plane->causticTexels = {static_cast<std::uint8_t>(u0),
                              static_cast<std::uint8_t>(v0),
                              static_cast<std::uint8_t>(u1),
                              static_cast<std::uint8_t>(v1)};
      shade(memory, draw, *plane);
      return;
    }
  }
  Lattice lattice(memory, draw, clock_.ticks(memory.core()), styleOf(kind));
  if (kind == Kind::Fall) {
    if (draw.quad) {
      lattice.fall();
    } else {
      lattice.still();
    }
  } else if (draw.quad) {
    lattice.quads();
  } else {
    lattice.triangles();
  }
}

psx::present::SurfaceScene WaterSurface::sceneAt(Core &core, double ticks) const {
  psx::present::SurfaceScene scene = surfaceScene(core, ticks);
  for (std::size_t n = 0; n < ripples_.size(); ++n) {
    const Ripple &ripple = ripples_[n];
    // Ticks since its start over the u16 wrap; a replay before the tick it was seen at draws none yet.
    const double age = std::remainder(ticks - ripple.start, kTickWrap);
    if (ripple.amplitude > 0.0F && age > 0.0 && age < kRippleTicks) {
      scene.ripples.at(n) = {ripple.x, ripple.z, static_cast<float>(age), ripple.amplitude};
    }
  }
  return scene;
}

void WaterSurface::addRipple(const Ripple &ripple) {
  const auto same = std::ranges::find_if(ripples_, [&](const Ripple &r) {
    return r.amplitude > 0.0F && r.start == ripple.start && std::abs(r.x - ripple.x) < kSameSplash &&
           std::abs(r.z - ripple.z) < kSameSplash;
  });
  if (same != ripples_.end()) {
    same->amplitude = std::max(same->amplitude, ripple.amplitude);
    return;
  }
  lucent::debug("water", "ripple at ({}, {}) tick {} amplitude {}", ripple.x, ripple.z, ripple.start, ripple.amplitude);
  ripples_.at(nextRipple_) = ripple;
  nextRipple_ = (nextRipple_ + 1) % ripples_.size();
}

void WaterSurface::sync(Core &core) {
  if (!ModSettings::betterWater()) {
    ripples_ = {};
    splashes_.reset();
    tombaInWater_ = false;
    return;
  }
  const auto tick = core.mem_r16(kFrameTick);
  const std::uint32_t area = AreaEntries::current(core);
  const auto tags = std::ranges::find_if(kSplashTags, [area](const SplashTags &splash) {
    return splash.area == area;
  });
  for (std::uint32_t n = 0; n < kEffectNodeCount; ++n) {
    const std::uint32_t node = kEffectNodes + (n * kEffectNodeBytes);
    const std::uint8_t tag = core.mem_r8(node + 3u);
    const bool splash = tags != kSplashTags.end() && core.mem_r8(node + 1u) != 0u &&
                        std::ranges::find(tags->tags, tag) != tags->tags.end();
    if (splash && !splashes_[n]) {
      const auto x = static_cast<std::int16_t>(core.mem_r16(node + 0x2Cu));
      const auto z = static_cast<std::int16_t>(core.mem_r16(node + 0x30u));
      addRipple({.x = static_cast<float>(x), .z = static_cast<float>(z), .start = tick, .amplitude = kSplashAmplitude});
    }
    splashes_[n] = splash;
  }
  const std::uint32_t g = player::ActorTomba::G_ADDR;
  const std::uint8_t group = core.mem_r8(g + tomba_field::kGroup);
  const std::uint8_t mode = core.mem_r8(g + tomba_field::kMode);
  const bool swimming = group == kActionModes && (mode == kSwim || mode == kCarrySwim);
  const bool inWater = swimming || (group == kHazardSubstates && (mode == kThrowBack || mode == kWaterFall));
  // The whole units of his 16.16 place.
  const std::array<std::int16_t, 2> at{static_cast<std::int16_t>(core.mem_r16(g + tomba_field::kX + 2u)),
                                       static_cast<std::int16_t>(core.mem_r16(g + tomba_field::kZ + 2u))};
  if (inWater && !tombaInWater_) {
    addRipple({.x = static_cast<float>(at[0]), .z = static_cast<float>(at[1]), .start = tick, .amplitude = kEntryAmplitude});
    lastWake_ = tick;
    wakeAt_ = at;
  } else if (swimming && static_cast<std::uint16_t>(tick - lastWake_) >= kWakeTicks && at != wakeAt_) {
    addRipple({.x = static_cast<float>(at[0]), .z = static_cast<float>(at[1]), .start = tick, .amplitude = kWakeAmplitude});
    lastWake_ = tick;
    wakeAt_ = at;
  }
  tombaInWater_ = inWater;
}

void WaterSurface::scene(Core &core, std::uint32_t ot, std::uint32_t root) {
  // One scene a walk, at its start.
  if (core.hostPackets.revision() != sceneRevision_ || ot != sceneTable_) {
    const auto words = psx::gpu::HostEntryWords::surfaceScene(sceneAt(core, clock_.ticks(core)));
    core.hostPackets.insertBefore(core, root, root, words);
    sceneRevision_ = core.hostPackets.revision();
    sceneTable_ = ot;
  }
}

void WaterSurface::shade(const psx::present::EmitMemory &memory,
                         const Draw &draw,
                         const psx::present::SurfacePolygon &plane) {
  Core &core = memory.core();
  const std::uint32_t root = OrderingTable(memory, draw.ot).slot(OrderingTable::kFarthestBucket);
  scene(core, draw.ot, root);
  const auto words = psx::gpu::HostEntryWords::surfacePolygon(plane);
  core.hostPackets.insertBefore(core, root, draw.packet, words);
}

psx::present::SurfacePolygon WaterSurface::level(double height, std::array<std::uint8_t, 4> causticTexels) {
  const psx::present::SurfacePlane plane{.height = static_cast<float>(height), .slopeX = 0.0F, .slopeZ = 0.0F};
  const Style style = styleOf(Kind::Water);
  return {.planes = {plane, plane},
          .ownShare = static_cast<float>(style.share),
          .causticShare = static_cast<float>(kCausticShare),
          .causticTexels = causticTexels};
}

void WaterSurface::shadeHosted(const psx::present::EmitMemory &memory,
                              const Hosted &hosted,
                              const psx::present::SurfacePolygon &plane,
                              psx::gpu::PacketView packet) {
  Core &core = memory.core();
  const std::uint32_t root = OrderingTable(memory, hosted.ot).slot(OrderingTable::kFarthestBucket);
  scene(core, hosted.ot, root);
  const auto words = psx::gpu::HostEntryWords::surfacePolygon(plane);
  if (hosted.after) {
    core.hostPackets.insertAfter(core, root, hosted.node, {words, {}}, hosted.site);
    core.hostPackets.insertAfter(core, root, hosted.node, packet, hosted.site);
  } else {
    core.hostPackets.insertBefore(core, root, hosted.node, {words, {}}, hosted.site);
    core.hostPackets.insertBefore(core, root, hosted.node, packet, hosted.site);
  }
}

} // namespace tomba::render

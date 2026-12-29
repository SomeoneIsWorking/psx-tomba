// game/render/open_sea.cpp — OpenSea. See open_sea.h.
#include "open_sea.h"

#include "seaside_sun.h"
#include "sky_clouds.h"
#include "tile_grid_layer.h"

#include "camera_lattice.h"
#include "clipped_water.h"
#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "gp0_primitive_decode.h"
#include "gte_control.h"
#include "guest_ordering_table.h"
#include "host_entry_words.h"
#include "sky_shade_words.h"
#include "view_clip.h"
#include "water_surface.h"
#include "wide_window.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

namespace tomba::render {
namespace {

constexpr std::uint32_t kBackdropBucket = 0x7FFu;
constexpr std::uint32_t kSite = 0x80115598u; // the grid emitter the sea stands in for

struct Colour {
  double r, g, b;
};
// The painted panorama's colours over the town: its horizon, its sky's top and its sea under the shore water.
constexpr Colour kHorizon{140.0, 206.0, 230.0};
constexpr Colour kZenith{33.0, 58.0, 160.0};
constexpr Colour kSea{24.0, 168.0, 232.0};
// The continued shore water's mean colour, where the flat sea takes over from it.
constexpr Colour kWater{135.0, 255.0, 255.0};

struct Layer {
  double y; // world Y, down
  std::uint16_t texPage;
  std::uint16_t clut;
  double u0, v0, u1, v1; // one tile of the texture
};
// The shore water's caustic surface, B+F, and the seabed under it, opaque.
constexpr Layer kSurface{-128.0, 0x002F, 0x3AFF, 0.0, 72.0, 62.0, 135.0};
constexpr Layer kSeabed{640.0, 0x000E, 0x3A7F, 176.0, 208.0, 222.0, 255.0};
// The shore records' modulation: the caustics' full strength and the seabed's.
constexpr double kSurfaceShade = 128.0;
constexpr double kSeabedShade = 64.0;
// B+F for the fade layer's untextured triangles.
constexpr std::uint32_t kAdditiveMode = 0xE100002Fu;

// World units a texture tile spans, about the shore records' own.
constexpr double kTile = 576.0;
// The continued water fades into the flat sea between these distances from the eye.
constexpr double kDetailStart = 8.0 * kTile;
constexpr double kDetailEnd = 15.0 * kTile;
// Past the continued water the flat sea deepens from the water's colour to the panorama's sea by this distance, or by
// this share of the way to the haze's end if that is nearer, so the change is the sky op's per pixel alone.
constexpr double kDeepSea = 60.0 * kTile;
constexpr double kDeepShare = 0.3;
// The far sea's flat colour is whole horizon colour by here, or by its curved horizon if that is nearer.
constexpr double kHazeEnd = 320.0 * kTile;
// Elevation (radians) at which the sky has shaded fully to the zenith colour: the painted sky's 30 rows at H 350.
constexpr double kZenithElevation = 0.09;
constexpr Colour kSunColour{255.0, 236.0, 196.0};
// The far sea's chop: each wave's length (world units), heading (radians from +x toward +z), slope, and period in
// frame ticks, a divisor of the u16 tick's wrap so the phase carries over it.
struct Chop {
  double wavelength;
  double heading;
  double slope;
  double periodTicks;
};
// Lengths with no common measure and headings spread round one wind, so the sum never repeats as stripes.
constexpr std::array kChop{
    Chop{.wavelength = 1100.0, .heading = 0.35, .slope = 0.09, .periodTicks = 512.0},
    Chop{.wavelength = 760.0, .heading = -0.25, .slope = 0.08, .periodTicks = 256.0},
    Chop{.wavelength = 610.0, .heading = 1.0, .slope = 0.07, .periodTicks = 256.0},
    Chop{.wavelength = 450.0, .heading = 0.6, .slope = 0.065, .periodTicks = 128.0},
    Chop{.wavelength = 340.0, .heading = -0.7, .slope = 0.06, .periodTicks = 128.0},
    Chop{.wavelength = 260.0, .heading = 1.6, .slope = 0.05, .periodTicks = 128.0},
    Chop{.wavelength = 190.0, .heading = 0.1, .slope = 0.045, .periodTicks = 64.0},
    Chop{.wavelength = 140.0, .heading = -1.3, .slope = 0.04, .periodTicks = 64.0},
};
static_assert(kChop.size() == psx::present::SkyScene::kWaves, "the sky scene's waves");
// The sun's glint in the far sea: its strength and the reflection's power.
constexpr double kGlint = 1.5;
constexpr double kGlintPower = 400.0;
// Screen rows just past the display's top and bottom.
constexpr double kTopRow = -2.0;
constexpr double kBottomRow = 242.0;

double smoothstep(double from, double to, double x) {
  const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
  return t * t * (3.0 - 2.0 * t);
}

Colour mix(const Colour &a, const Colour &b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

std::uint32_t rgb(double r, double g, double b) {
  const auto channel = [](double v) {
    return static_cast<std::uint32_t>(std::clamp(std::lround(v), 0L, 255L));
  };
  return channel(r) | (channel(g) << 8u) | (channel(b) << 16u);
}

class Painter {
public:
  Painter(const psx::present::EmitMemory &memory, std::uint32_t header, ShoreWater &shore)
      : memory_(memory), core_(memory.core()), table_(OrderingTable::active(memory)),
        root_(table_.slot(kBackdropBucket)), header_(header), shore_(shore),
        water_(ModSettings::betterWater() ? &sessionOf(&core_).waterSurface : nullptr),
        projection_(ViewClip::Projection::read(core_.gte())), pose_(ViewClip::Pose::read(core_.gte())) {
    const psx::present::CullWindow window = tomba::wide_window::drawWindow(&core_);
    columns_ = {static_cast<double>(window.left), static_cast<double>(window.right)};
    const std::array<double, 3> &t = pose_.translation;
    // The eye in world space: -R^T T.
    for (std::size_t c = 0; c < 3; ++c) {
      eye_[c] = -(pose_.rotation[0][c] * t[0] + pose_.rotation[1][c] * t[1] + pose_.rotation[2][c] * t[2]);
    }
  }

  // The world polygons after this shade against the scene drawn from the sun for this draw (SunShadows).
  void shadowScene() {
    const std::optional<std::uint32_t> id = core_.shadowScenes.current();
    if (!id) {
      return;
    }
    psx::present::ShadowSceneRef scene{.id = *id};
    for (std::size_t r = 0; r < 3; ++r) {
      for (std::size_t c = 0; c < 3; ++c) {
        scene.view.rotation.at(r * 3 + c) = static_cast<float>(pose_.rotation[r][c]);
      }
      scene.view.translation.at(r) = static_cast<float>(pose_.translation.at(r));
    }
    scene.view.focal = static_cast<float>(projection_.h);
    scene.view.centreX = static_cast<float>(projection_.ofx);
    scene.view.centreY = static_cast<float>(projection_.ofy);
    const auto words = psx::gpu::HostEntryWords::shadowScene(scene);
    insert(psx::gpu::PacketBuffer<psx::gpu::HostEntryWords::kShadowSceneWords>(std::span(words)));
  }

  // The whole screen shaded per pixel (psx::present::SkyShade): the sky, and under the horizon the far sea past the
  // near water this draws over it.
  void sky() {
    const double left = columns_.left - 1.0;
    const double right = columns_.right + 1.0;
    ClipPolygon polygon;
    for (const ScreenPoint &p :
         {ScreenPoint{left, kTopRow}, {right, kTopRow}, {right, kBottomRow}, {left, kBottomRow}}) {
      polygon.push(
          {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, p.x - projection_.ofx, p.y - projection_.ofy, projection_.h});
    }
    const ClipPolygon shown = ViewClip::visible(projection_, polygon, columns_);
    if (shown.size() < 3) {
      return;
    }
    psx::present::SkyShade shade;
    for (std::size_t r = 0; r < 3; ++r) {
      const double up = r == 1 ? -1.0 : 1.0;
      for (std::size_t c = 0; c < 3; ++c) {
        shade.view.at(r * 3 + c) = static_cast<float>(up * pose_.rotation[c][r]);
      }
    }
    shade.focal = static_cast<float>(projection_.h);
    shade.centreX = static_cast<float>(projection_.ofx);
    shade.centreY = static_cast<float>(projection_.ofy);
    const double sunLength = std::hypot(kSeasideSun[0], kSeasideSun[1], kSeasideSun[2]);
    const double eyeHeight = kSurface.y - eye_[1];
    for (std::size_t c = 0; c < 3; ++c) {
      const double up = c == 1 ? -1.0 : 1.0;
      shade.eye.at(c) = static_cast<float>(c == 1 ? eyeHeight : eye_[c]);
      shade.sun.at(c) = static_cast<float>(up * kSeasideSun.at(c) / sunLength);
    }
    shade.horizon = rgb(kHorizon.r, kHorizon.g, kHorizon.b);
    shade.zenith = rgb(kZenith.r, kZenith.g, kZenith.b);
    shade.sunColour = rgb(kSunColour.r, kSunColour.g, kSunColour.b);
    shade.zenithElevation = static_cast<float>(kZenithElevation);
    shade.polygons = static_cast<std::uint32_t>(shown.size() - 2);
    const double ticks = sessionOf(&core_).skyClock.ticks(core_);
    SkyClouds::Sky clouds = sessionOf(&core_).skyClouds.read(memory_,
                                                             TileGridLayer::kNode,
                                                             ticks,
                                                             {.eyeX = eye_[0],
                                                              .eyeZ = eye_[2],
                                                              .eyeHeight = eyeHeight,
                                                              .focal = projection_.h,
                                                              .centreY = static_cast<double>(projection_.ofy)});
    shade.horizonDip = static_cast<float>(clouds.horizonDip);
    hazeEnd_ = hazeEnd(eyeHeight, clouds.horizonDip);
    deepSea_ = std::clamp(kDeepShare * hazeEnd_, 2.0 * kDetailEnd, kDeepSea);
    psx::present::SkyScene &scene = clouds.scene;
    farSea(scene, ticks);
    const auto sceneWords = psx::gpu::HostEntryWords::skyScene(scene);
    insert(psx::gpu::PacketBuffer<psx::gpu::HostEntryWords::kSkySceneWords>(std::span(sceneWords)));
    const auto words = psx::gpu::SkyShadeWords::gp0(shade);
    insert(psx::gpu::PacketBuffer<psx::gpu::SkyShadeWords::kGp0Words>(std::span(words)));
    emitFlat(shown);
  }

  // The far sea the sky op shades per pixel: the flat sea's colours by distance (seaColour), the chop and the glint.
  void farSea(psx::present::SkyScene &scene, double ticks) const {
    scene.seaNear = {static_cast<float>(kWater.r),
                     static_cast<float>(kWater.g),
                     static_cast<float>(kWater.b),
                     static_cast<float>(kDetailEnd)};
    scene.seaDeep = {static_cast<float>(kSea.r),
                     static_cast<float>(kSea.g),
                     static_cast<float>(kSea.b),
                     static_cast<float>(deepSea_)};
    scene.seaLight = {static_cast<float>(hazeEnd_), static_cast<float>(kGlint), static_cast<float>(kGlintPower), 0.0F};
    for (std::size_t n = 0; n < kChop.size(); ++n) {
      const Chop &chop = kChop.at(n);
      const double k = 2.0 * std::numbers::pi / chop.wavelength;
      const double phase = 2.0 * std::numbers::pi * std::fmod(ticks / chop.periodTicks, 1.0);
      scene.waves.at(n) = {static_cast<float>(k * std::cos(chop.heading)),
                           static_cast<float>(k * std::sin(chop.heading)),
                           static_cast<float>(chop.slope),
                           static_cast<float>(phase)};
    }
  }

  // The shore water continued past its records: the seabed fading into the flat sea, then the caustics where the
  // records' own are weaker than full.
  void nearSea() {
    const auto reach = static_cast<std::int64_t>(std::ceil(kDetailEnd / kTile));
    const auto ci = static_cast<std::int64_t>(std::floor(eye_[0] / kTile));
    const auto ck = static_cast<std::int64_t>(std::floor(eye_[2] / kTile));
    const auto side = static_cast<std::size_t>(2 * reach + 2);
    // Each lattice corner's detail.
    std::vector<double> details(side * side);
    shore_.aim({.i = ci - reach, .k = ck - reach, .side = side, .spacing = kTile});
    for (std::size_t k = 0; k < side; ++k) {
      for (std::size_t i = 0; i < side; ++i) {
        const double x = static_cast<double>(ci - reach + static_cast<std::int64_t>(i)) * kTile;
        const double z = static_cast<double>(ck - reach + static_cast<std::int64_t>(k)) * kTile;
        details[k * side + i] = detail(x, z);
      }
    }
    // The detailed tiles the view shows, each corner with the caustics the records leave to it.
    std::vector<Tile> tiles;
    for (std::size_t k = 0; k + 1 < side; ++k) {
      for (std::size_t i = 0; i + 1 < side; ++i) {
        const std::array<std::array<std::size_t, 2>, 4> at{{{i, k}, {i + 1, k}, {i + 1, k + 1}, {i, k + 1}}};
        Tile tile{ci - reach + static_cast<std::int64_t>(i), ck - reach + static_cast<std::int64_t>(k), {}, {}};
        bool detailed = false;
        for (std::size_t n = 0; n < at.size(); ++n) {
          tile.detail[n] = details[at[n][1] * side + at[n][0]];
          detailed = detailed || tile.detail[n] > 0.0;
        }
        if (!detailed || !shown(tile)) {
          continue;
        }
        for (std::size_t n = 0; n < at.size(); ++n) {
          const double d = tile.detail[n];
          tile.caustic[n] = d > 0.0 ? d * (1.0 - shore_.latticeStrength(at[n][0], at[n][1])) : 0.0;
        }
        tiles.push_back(tile);
      }
    }
    for (const Tile &tile : tiles) {
      textured(tile, kSeabed, kSeabedShade, tile.detail, 0x34u);
    }
    insert(psx::gpu::PacketBuffer<1>(std::array{kAdditiveMode}));
    for (const Tile &tile : tiles) {
      fade(tile);
    }
    // With better water the continued surface is shaded per pixel as the shore records are (plan 0075 step 6).
    const std::optional<psx::present::SurfacePolygon> surface =
        water_ != nullptr ? std::optional(WaterSurface::level(kSurface.y,
                                                              {static_cast<std::uint8_t>(kSurface.u0),
                                                               static_cast<std::uint8_t>(kSurface.v0),
                                                               static_cast<std::uint8_t>(kSurface.u1),
                                                               static_cast<std::uint8_t>(kSurface.v1)}))
                          : std::nullopt;
    placeSeabeds();
    for (const Tile &tile : tiles) {
      textured(tile, kSurface, kSurfaceShade, tile.caustic, 0x36u, Slot::ByDepth, surface);
    }
  }

private:
  struct Tile {
    std::int64_t i, k;
    std::array<double, 4> detail;  // per corner, 1 near to 0 at kDetailEnd
    std::array<double, 4> caustic; // per corner, the caustics' share of full strength
  };
  struct ScreenPoint {
    double x, y;
  };

  // A shore seabed record on screen and the bucket it sorts to.
  struct Seabed {
    double left, top, right, bottom;
    std::uint32_t bucket;
  };

  // The seabed records the ground draws in this view.
  void placeSeabeds() {
    seabeds_.clear();
    for (const auto &[record, seabed] : shore_.seabeds()) {
      ClipPolygon polygon;
      for (std::size_t n = 0; n < seabed.count; ++n) {
        const auto [x, y, z] = seabed.corners.at(n);
        polygon.push({x, y, z, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0});
      }
      ViewClip::placeExact(pose_, polygon.points());
      const std::optional<std::uint32_t> bucket = ClippedWater::groundBucket(core_, polygon);
      const ClipPolygon shown = ViewClip::visible(projection_, polygon, columns_);
      if (bucket && shown.size() >= 3) {
        seabeds_.push_back(onScreen(shown, *bucket));
      }
    }
  }

  [[nodiscard]] Seabed onScreen(const ClipPolygon &shown, std::uint32_t bucket) const {
    const ViewClip::Screen first = ViewClip::screen(projection_, shown[0]);
    Seabed box{.left = first.x, .top = first.y, .right = first.x, .bottom = first.y, .bucket = bucket};
    for (std::size_t n = 1; n < shown.size(); ++n) {
      const ViewClip::Screen at = ViewClip::screen(projection_, shown[n]);
      box.left = std::min(box.left, at.x);
      box.top = std::min(box.top, at.y);
      box.right = std::max(box.right, at.x);
      box.bottom = std::max(box.bottom, at.y);
    }
    return box;
  }

  // `bucket`, or nearer: just in front of every seabed record the surface lies over on screen. A large record's mean
  // depth can be nearer than a surface tile's, and the opaque seabed then covered the tile (issue 0087).
  [[nodiscard]] std::uint32_t overSeabed(const ClipPolygon &shown, std::uint32_t bucket) const {
    const Seabed tile = onScreen(shown, bucket);
    for (const Seabed &seabed : seabeds_) {
      if (seabed.left < tile.right && seabed.right > tile.left && seabed.top < tile.bottom &&
          seabed.bottom > tile.top && seabed.bucket > static_cast<std::uint32_t>(OrderingTable::kNearestBucket)) {
        bucket = std::min(bucket, seabed.bucket - 1u);
      }
    }
    return bucket;
  }

  static std::array<std::array<double, 2>, 4> corners(double x0, double z0, double size) {
    return {{{x0, z0}, {x0 + size, z0}, {x0 + size, z0 + size}, {x0, z0 + size}}};
  }

  [[nodiscard]] double distance(double x, double z) const {
    return std::hypot(x - eye_[0], z - eye_[2]);
  }

  // The flat sea's colour at distance `d`: the continued water's deepening to the panorama's sea, hazing only toward
  // the horizon, as the painted sea stays deep up to a thin light line.
  [[nodiscard]] Colour seaColour(double d) const {
    const Colour deep = mix(kWater, kSea, smoothstep(kDetailEnd, deepSea_, d));
    return mix(deep, kHorizon, std::pow(std::clamp(d / hazeEnd_, 0.0, 1.0), 4.0));
  }

  // Where the sea is all horizon colour: kHazeEnd, or nearer the curved sea's horizon from `eyeHeight` over it, the
  // sky op's sphere whose horizon lies `dip` below level.
  [[nodiscard]] static double hazeEnd(double eyeHeight, double dip) {
    if (eyeHeight <= 0.0 || dip <= 0.0) {
      return kHazeEnd;
    }
    const double radius = eyeHeight * std::cos(dip) / (1.0 - std::cos(dip));
    return std::min(kHazeEnd, radius * std::sin(dip));
  }

  [[nodiscard]] double detail(double x, double z) const {
    return 1.0 - smoothstep(kDetailStart, kDetailEnd, distance(x, z));
  }

  // A world polygon on the sea plane in its vertex colours.
  void flat(ClipPolygon polygon) {
    ViewClip::placeExact(pose_, polygon.points());
    emitFlat(ViewClip::visible(projection_, polygon, columns_));
  }

  [[nodiscard]] static std::array<std::array<double, 2>, 4> tileCorners(const Tile &tile) {
    return corners(static_cast<double>(tile.i) * kTile, static_cast<double>(tile.k) * kTile, kTile);
  }

  // Whether the view may show any of the tile's layers: the box between its surface and its seabed is not wholly past
  // one bound of the view, past which ViewClip::visible keeps nothing of either.
  [[nodiscard]] bool shown(const Tile &tile) const {
    std::array<ClipPoint, 8> box{};
    const auto cs = tileCorners(tile);
    for (std::size_t n = 0; n < cs.size(); ++n) {
      const auto [x, z] = cs[n];
      box[n] = {x, kSeabed.y, z, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
      box[n + cs.size()] = {x, kSurface.y, z, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    }
    ViewClip::placeExact(pose_, box);
    return !ViewClip::outside(projection_, box, columns_);
  }

  // Where a textured layer's triangles go: under everything in the backdrop bucket, or in the ground bucket their
  // depth sorts them to, as the shore records' own surface is, so it covers the records' seabed under it.
  enum class Slot : std::uint8_t { Backdrop, ByDepth };

  // The tile in `layer`'s texture, each corner modulated by `full` times its weight; shaded per pixel as `surface`
  // when given.
  void textured(const Tile &tile,
                const Layer &layer,
                double full,
                const std::array<double, 4> &weight,
                std::uint32_t code,
                Slot slot = Slot::Backdrop,
                const std::optional<psx::present::SurfacePolygon> &surface = std::nullopt) {
    if (std::ranges::all_of(weight, [](double w) {
          return w <= 0.0;
        })) {
      return;
    }
    const std::array<std::array<double, 2>, 4> uv{
        {{layer.u0, layer.v0}, {layer.u1, layer.v0}, {layer.u1, layer.v1}, {layer.u0, layer.v1}}};
    ClipPolygon polygon;
    const auto cs = tileCorners(tile);
    for (std::size_t n = 0; n < cs.size(); ++n) {
      const auto [x, z] = cs[n];
      const double shade = full * weight[n];
      polygon.push({x, layer.y, z, uv[n][0], uv[n][1], shade, shade, shade, 0.0, 0.0, 0.0});
    }
    ViewClip::placeExact(pose_, polygon.points());
    std::optional<std::uint32_t> bucket =
        slot == Slot::ByDepth ? ClippedWater::groundBucket(core_, polygon) : std::nullopt;
    const ClipPolygon shown = ViewClip::visible(projection_, polygon, columns_);
    if (bucket && shown.size() >= 3) {
      bucket = overSeabed(shown, *bucket);
    }
    for (std::size_t n = 1; n + 1 < shown.size(); ++n) {
      const std::array<const ClipPoint *, 3> tri{&shown[0], &shown[n], &shown[n + 1]};
      const auto packet =
          ClippedWater::triangle(projection_, tri, {.clut = layer.clut, .texPage = layer.texPage}, code);
      if (surface) {
        water_->shadeHosted(memory_,
                            {.ot = table_.base(),
                             .node = bucket ? table_.slot(*bucket) : header_,
                             .after = bucket.has_value(),
                             .site = kSite},
                            *surface,
                            packet.view());
      } else if (bucket) {
        core_.hostPackets.insertAfter(core_, root_, table_.slot(*bucket), packet.view(), kSite);
      } else {
        insert(packet);
      }
    }
  }

  // The flat sea's colour added over the seabed as its modulation falls, so the two meet at kDetailEnd.
  void fade(const Tile &tile) {
    if (std::ranges::all_of(tile.detail, [](double d) {
          return d >= 1.0;
        })) {
      return;
    }
    ClipPolygon polygon;
    const auto cs = tileCorners(tile);
    for (std::size_t n = 0; n < cs.size(); ++n) {
      const auto [x, z] = cs[n];
      const Colour c = mix({0.0, 0.0, 0.0}, seaColour(distance(x, z)), 1.0 - tile.detail[n]);
      polygon.push({x, kSeabed.y, z, 0.0, 0.0, c.r, c.g, c.b, 0.0, 0.0, 0.0});
    }
    ViewClip::placeExact(pose_, polygon.points());
    emitFlat(ViewClip::visible(projection_, polygon, columns_), 0x32u);
  }

  void emitFlat(const ClipPolygon &shown, std::uint32_t code = 0x30u) {
    for (std::size_t n = 1; n + 1 < shown.size(); ++n) {
      const std::array<const ClipPoint *, 3> tri{&shown[0], &shown[n], &shown[n + 1]};
      psx::gpu::PacketBuffer<6> packet;
      for (std::size_t v = 0; v < tri.size(); ++v) {
        const ClipPoint &p = *tri[v];
        packet.store(v * 2, rgb(p.r, p.g, p.b) | (v == 0 ? code << 24u : 0u));
        packet.storeVertex(v * 2 + 1, ClippedWater::vertex(projection_, p));
      }
      insert(packet);
    }
  }

  template <std::size_t Count> void insert(const psx::gpu::PacketBuffer<Count> &packet) {
    core_.hostPackets.insertBefore(core_, root_, header_, packet.view(), kSite);
  }

  const psx::present::EmitMemory &memory_;
  Core &core_;
  OrderingTable table_;
  std::uint32_t root_;
  std::uint32_t header_;
  ShoreWater &shore_;
  WaterSurface *water_; // better water's owner while the setting is on
  // The view, read once per draw.
  ViewClip::Projection projection_;
  ViewClip::Pose pose_;
  ViewClip::Columns columns_{};
  std::array<double, 3> eye_{};
  std::vector<Seabed> seabeds_;
  double hazeEnd_ = kHazeEnd; // where the flat sea is all horizon colour this draw
  double deepSea_ = kDeepSea; // where it is all the panorama's sea
};

} // namespace

void OpenSea::markDepth(Core &core) {
  // A tile passing behind a cliff sorts against the cliff's long triangles by its mean depth alone, so the slot order
  // draws it over them or under as the camera turns.
  core.depthTest.mark(kSite, psx::present::DepthOrder::Tested);
}

void OpenSea::draw(const psx::present::EmitMemory &memory, std::uint32_t header, ShoreWater &shore) {
  psx::cpu::Gte &gte = memory.core().gte();
  const psx::present::GteGuard guard(gte);
  psx::gte::RotationWords rotation{};
  for (std::size_t w = 0; w < rotation.size(); ++w) {
    rotation[w] = memory.mem_r32(CameraLattice::kCameraMatrix + w * 4u);
  }
  psx::gte::TranslationWords translation{};
  for (std::size_t w = 0; w < translation.size(); ++w) {
    translation[w] = memory.mem_r32(CameraLattice::kCameraMatrix + 0x14u + w * 4u);
  }
  gte.loadRotation(rotation);
  gte.loadTranslation(translation);
  Painter painter(memory, header, shore);
  painter.shadowScene();
  painter.sky();
  painter.nearSea();
}

} // namespace tomba::render

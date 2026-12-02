// game/render/open_sea.cpp — OpenSea. See open_sea.h.
#include "open_sea.h"

#include "seaside_sun.h"

#include "camera_lattice.h"
#include "core.h"
#include "game.h"
#include "gp0_primitive_decode.h"
#include "gte_control.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "host_entry_words.h"
#include "sky_shade_words.h"
#include "view_clip.h"
#include "wide_window.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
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
// The flat sea deepens from the water's colour to the panorama's sea by this distance.
constexpr double kDeepSea = 60.0 * kTile;
// The flat sea: rings around the eye out to where its colour is the horizon's, the first kFirstRing wide and each
// next kRingGrowth times wider, in kRingSegments.
constexpr double kHazeEnd = 320.0 * kTile;
constexpr double kFirstRing = 2.0 * kTile;
constexpr double kRingGrowth = 1.5;
constexpr int kRingSegments = 48;
// Elevation (radians) at which the sky has shaded fully to the zenith colour: the painted sky's 30 rows at H 350.
constexpr double kZenithElevation = 0.09;
constexpr Colour kSunColour{255.0, 236.0, 196.0};
// The cloud layer's world heights above the sea and the world units one noise cell spans.
constexpr double kCloudBase = 4000.0;
constexpr double kCloudTop = 7000.0;
constexpr double kCloudScale = 2600.0;
constexpr double kCloudCover = 0.45;
constexpr double kFieldsPerSecond = 59.94;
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
  Painter(const psx::present::EmitMemory &memory, std::uint32_t header, const ShoreWater &shore)
      : core_(memory.core()), gte_(core_.gte()), root_(OrderingTable::active(memory).slot(kBackdropBucket)),
        header_(header), shore_(shore) {
    const psx::present::CullWindow window = tomba::wide_window::drawWindow(&core_);
    columns_ = {static_cast<double>(window.left), static_cast<double>(window.right)};
    h_ = static_cast<double>(gte_.readControl(psx::gte::kH) & 0xFFFFu);
    ofx_ = static_cast<double>(static_cast<std::int32_t>(gte_.readControl(psx::gte::kOfx))) / 65536.0;
    ofy_ = static_cast<double>(static_cast<std::int32_t>(gte_.readControl(psx::gte::kOfy))) / 65536.0;
    rotation_ = psx::present::rotationMatrix(gte_.storeRotation());
    std::array<double, 3> &t = translation_;
    for (std::size_t i = 0; i < t.size(); ++i) {
      t[i] = static_cast<double>(static_cast<std::int32_t>(gte_.readControl(psx::gte::kTranslationX + i)));
    }
    // The eye in world space: -R^T T.
    for (std::size_t c = 0; c < 3; ++c) {
      eye_[c] = -(rotation_[0][c] * t[0] + rotation_[1][c] * t[1] + rotation_[2][c] * t[2]);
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
        scene.view.rotation.at(r * 3 + c) = static_cast<float>(rotation_[r][c]);
      }
      scene.view.translation.at(r) = static_cast<float>(translation_.at(r));
    }
    scene.view.focal = static_cast<float>(h_);
    scene.view.centreX = static_cast<float>(ofx_);
    scene.view.centreY = static_cast<float>(ofy_);
    const auto words = psx::gpu::HostEntryWords::shadowScene(scene);
    insert(psx::gpu::PacketBuffer<psx::gpu::HostEntryWords::kShadowSceneWords>(std::span(words)));
  }

  // The whole screen shaded per pixel (psx::present::SkyShade), under the sea, when any sky shows above it.
  void sky() {
    const double left = columns_.left - 1.0;
    const double right = columns_.right + 1.0;
    if (std::max(horizonRow(left), horizonRow(right)) <= kTopRow) {
      return;
    }
    std::vector<ClipPoint> polygon;
    for (const ScreenPoint &p :
         {ScreenPoint{left, kTopRow}, {right, kTopRow}, {right, kBottomRow}, {left, kBottomRow}}) {
      polygon.push_back({0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, p.x - ofx_, p.y - ofy_, h_});
    }
    const std::vector<ClipPoint> shown = ViewClip::visible(gte_, std::move(polygon), columns_);
    if (shown.size() < 3) {
      return;
    }
    psx::present::SkyShade shade;
    for (std::size_t r = 0; r < 3; ++r) {
      const double up = r == 1 ? -1.0 : 1.0;
      for (std::size_t c = 0; c < 3; ++c) {
        shade.view.at(r * 3 + c) = static_cast<float>(up * rotation_[c][r]);
      }
    }
    shade.focal = static_cast<float>(h_);
    shade.centreX = static_cast<float>(ofx_);
    shade.centreY = static_cast<float>(ofy_);
    const double sunLength = std::hypot(kSeasideSun[0], kSeasideSun[1], kSeasideSun[2]);
    for (std::size_t c = 0; c < 3; ++c) {
      const double up = c == 1 ? -1.0 : 1.0;
      shade.eye.at(c) = static_cast<float>(up * (c == 1 ? eye_[c] - kSurface.y : eye_[c]));
      shade.sun.at(c) = static_cast<float>(up * kSeasideSun.at(c) / sunLength);
    }
    shade.time = static_cast<float>(static_cast<double>(core_.game->timing.displayField()) / kFieldsPerSecond);
    shade.horizon = rgb(kHorizon.r, kHorizon.g, kHorizon.b);
    shade.zenith = rgb(kZenith.r, kZenith.g, kZenith.b);
    shade.sunColour = rgb(kSunColour.r, kSunColour.g, kSunColour.b);
    shade.zenithElevation = static_cast<float>(kZenithElevation);
    shade.cloudBase = static_cast<float>(kCloudBase);
    shade.cloudTop = static_cast<float>(kCloudTop);
    shade.cloudScale = static_cast<float>(kCloudScale);
    shade.cloudCover = static_cast<float>(kCloudCover);
    shade.polygons = static_cast<std::uint32_t>(shown.size() - 2);
    const auto words = psx::gpu::SkyShadeWords::gp0(shade);
    insert(psx::gpu::PacketBuffer<psx::gpu::SkyShadeWords::kGp0Words>(std::span(words)));
    emitFlat(shown);
  }

  void farSea() {
    const double step = 2.0 * std::numbers::pi / kRingSegments;
    const auto radius = [](int ring) {
      return ring == 0 ? 0.0 : kFirstRing * std::pow(kRingGrowth, ring - 1);
    };
    const auto rings = static_cast<int>(std::ceil(std::log(kHazeEnd / kFirstRing) / std::log(kRingGrowth))) + 1;
    for (int ring = 0; ring < rings; ++ring) {
      const double inner = radius(ring);
      const double outer = radius(ring + 1);
      const Colour near = seaColour(inner);
      const Colour far = seaColour(outer);
      for (int n = 0; n < kRingSegments; ++n) {
        const double a0 = step * n;
        const double a1 = step * (n + 1);
        const auto at = [&](double radius, double angle, const Colour &c) {
          return ClipPoint{eye_[0] + radius * std::cos(angle),
                           kSurface.y,
                           eye_[2] + radius * std::sin(angle),
                           0.0,
                           0.0,
                           c.r,
                           c.g,
                           c.b,
                           0.0,
                           0.0,
                           0.0};
        };
        flat({at(inner, a0, near), at(outer, a0, far), at(outer, a1, far), at(inner, a1, near)});
      }
    }
  }

  // The shore water continued past its records: the seabed fading into the flat sea, then the caustics where the
  // records' own are weaker than full.
  void nearSea() {
    const auto reach = static_cast<std::int64_t>(std::ceil(kDetailEnd / kTile));
    const auto ci = static_cast<std::int64_t>(std::floor(eye_[0] / kTile));
    const auto ck = static_cast<std::int64_t>(std::floor(eye_[2] / kTile));
    const auto side = static_cast<std::size_t>(2 * reach + 2);
    // Each lattice corner's detail and the caustics the records leave to it.
    std::vector<double> details(side * side);
    std::vector<double> caustic(side * side);
    for (std::size_t k = 0; k < side; ++k) {
      for (std::size_t i = 0; i < side; ++i) {
        const double x = static_cast<double>(ci - reach + static_cast<std::int64_t>(i)) * kTile;
        const double z = static_cast<double>(ck - reach + static_cast<std::int64_t>(k)) * kTile;
        const double d = detail(x, z);
        details[k * side + i] = d;
        caustic[k * side + i] = d > 0.0 ? d * (1.0 - shore_.strength(x, z)) : 0.0;
      }
    }
    std::vector<Tile> tiles;
    for (std::size_t k = 0; k + 1 < side; ++k) {
      for (std::size_t i = 0; i + 1 < side; ++i) {
        const std::array<std::size_t, 4> at{k * side + i, k * side + i + 1, (k + 1) * side + i + 1, (k + 1) * side + i};
        Tile tile{ci - reach + static_cast<std::int64_t>(i), ck - reach + static_cast<std::int64_t>(k), {}, {}};
        bool detailed = false;
        for (std::size_t n = 0; n < at.size(); ++n) {
          tile.detail[n] = details[at[n]];
          tile.caustic[n] = caustic[at[n]];
          detailed = detailed || tile.detail[n] > 0.0;
        }
        if (detailed) {
          tiles.push_back(tile);
        }
      }
    }
    for (const Tile &tile : tiles) {
      textured(tile, kSeabed, kSeabedShade, tile.detail, 0x34u);
    }
    insert(psx::gpu::PacketBuffer<1>(std::array{kAdditiveMode}));
    for (const Tile &tile : tiles) {
      fade(tile);
    }
    for (const Tile &tile : tiles) {
      textured(tile, kSurface, kSurfaceShade, tile.caustic, 0x36u);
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

  static std::array<std::array<double, 2>, 4> corners(double x0, double z0, double size) {
    return {{{x0, z0}, {x0 + size, z0}, {x0 + size, z0 + size}, {x0, z0 + size}}};
  }

  [[nodiscard]] double distance(double x, double z) const {
    return std::hypot(x - eye_[0], z - eye_[2]);
  }

  // The flat sea's colour at distance `d`: the continued water's, hazing toward the horizon.
  [[nodiscard]] static Colour seaColour(double d) {
    const Colour deep = mix(kWater, kSea, smoothstep(kDetailStart, kDeepSea, d));
    return mix(deep, kHorizon, std::sqrt(std::clamp(d / kHazeEnd, 0.0, 1.0)));
  }

  [[nodiscard]] double detail(double x, double z) const {
    return 1.0 - smoothstep(kDetailStart, kDetailEnd, distance(x, z));
  }

  // The screen row of the horizon at column `x`: where a view ray turns level.
  [[nodiscard]] double horizonRow(double x) const {
    const double r01 = rotation_[0][1];
    const double r11 = rotation_[1][1];
    const double r21 = rotation_[2][1];
    if (std::abs(r11) < 1e-6) {
      return r21 * h_ > 0.0 ? 1e6 : -1e6;
    }
    return ofy_ - (r01 * (x - ofx_) + r21 * h_) / r11;
  }

  // A world polygon on the sea plane in its vertex colours.
  void flat(std::vector<ClipPoint> polygon) {
    emitFlat(ViewClip::visible(gte_, ViewClip::placeExact(gte_, std::move(polygon)), columns_));
  }

  [[nodiscard]] static std::array<std::array<double, 2>, 4> tileCorners(const Tile &tile) {
    return corners(static_cast<double>(tile.i) * kTile, static_cast<double>(tile.k) * kTile, kTile);
  }

  // The tile in `layer`'s texture, each corner modulated by `full` times its weight.
  void
  textured(const Tile &tile, const Layer &layer, double full, const std::array<double, 4> &weight, std::uint32_t code) {
    if (std::ranges::all_of(weight, [](double w) {
          return w <= 0.0;
        })) {
      return;
    }
    const std::array<std::array<double, 2>, 4> uv{
        {{layer.u0, layer.v0}, {layer.u1, layer.v0}, {layer.u1, layer.v1}, {layer.u0, layer.v1}}};
    std::vector<ClipPoint> polygon;
    const auto cs = tileCorners(tile);
    for (std::size_t n = 0; n < cs.size(); ++n) {
      const auto [x, z] = cs[n];
      const double shade = full * weight[n];
      polygon.push_back({x, layer.y, z, uv[n][0], uv[n][1], shade, shade, shade, 0.0, 0.0, 0.0});
    }
    const std::vector<ClipPoint> shown =
        ViewClip::visible(gte_, ViewClip::placeExact(gte_, std::move(polygon)), columns_);
    for (std::size_t n = 1; n + 1 < shown.size(); ++n) {
      const std::array<const ClipPoint *, 3> tri{&shown[0], &shown[n], &shown[n + 1]};
      psx::gpu::PacketBuffer<9> packet;
      for (std::size_t v = 0; v < tri.size(); ++v) {
        const ClipPoint &p = *tri[v];
        const std::uint32_t colour = rgb(p.r, p.g, p.b) | (v == 0 ? code << 24u : 0u);
        const auto texel = [](double t) {
          return static_cast<std::uint32_t>(std::clamp(std::lround(t), 0L, 255L));
        };
        const std::uint32_t uvWord = texel(p.u) | (texel(p.v) << 8u);
        const std::uint32_t attribute = v == 0 ? layer.clut : v == 1 ? layer.texPage : 0u;
        packet.store(v * 3, colour);
        packet.storeVertex(v * 3 + 1, vertex(p));
        packet.store(v * 3 + 2, uvWord | (attribute << 16u));
      }
      insert(packet);
    }
  }

  // The flat sea's colour added over the seabed as its modulation falls, so the two meet at kDetailEnd.
  void fade(const Tile &tile) {
    if (std::ranges::all_of(tile.detail, [](double d) {
          return d >= 1.0;
        })) {
      return;
    }
    std::vector<ClipPoint> polygon;
    const auto cs = tileCorners(tile);
    for (std::size_t n = 0; n < cs.size(); ++n) {
      const auto [x, z] = cs[n];
      const Colour c = mix({0.0, 0.0, 0.0}, seaColour(distance(x, z)), 1.0 - tile.detail[n]);
      polygon.push_back({x, kSeabed.y, z, 0.0, 0.0, c.r, c.g, c.b, 0.0, 0.0, 0.0});
    }
    emitFlat(ViewClip::visible(gte_, ViewClip::placeExact(gte_, std::move(polygon)), columns_), 0x32u);
  }

  [[nodiscard]] psx::gte::ProjectedVertex vertex(const ClipPoint &p) const {
    const ViewClip::Screen s = ViewClip::screen(gte_, p);
    return psx::gte::ProjectedVertex::nearest(
        {static_cast<float>(s.x), static_cast<float>(s.y), static_cast<float>(p.viewZ), 0.0f, 0u});
  }

  void emitFlat(const std::vector<ClipPoint> &shown, std::uint32_t code = 0x30u) {
    for (std::size_t n = 1; n + 1 < shown.size(); ++n) {
      const std::array<const ClipPoint *, 3> tri{&shown[0], &shown[n], &shown[n + 1]};
      psx::gpu::PacketBuffer<6> packet;
      for (std::size_t v = 0; v < tri.size(); ++v) {
        const ClipPoint &p = *tri[v];
        packet.store(v * 2, rgb(p.r, p.g, p.b) | (v == 0 ? code << 24u : 0u));
        packet.storeVertex(v * 2 + 1, vertex(p));
      }
      insert(packet);
    }
  }

  template <std::size_t Count> void insert(const psx::gpu::PacketBuffer<Count> &packet) {
    core_.hostPackets.insertBefore(core_, root_, header_, packet.view(), kSite);
  }

  Core &core_;
  psx::cpu::Gte &gte_;
  std::uint32_t root_;
  std::uint32_t header_;
  const ShoreWater &shore_;
  ViewClip::Columns columns_{};
  double h_ = 0.0;
  double ofx_ = 0.0;
  double ofy_ = 0.0;
  lucent::rotation::Matrix3 rotation_{};
  std::array<double, 3> translation_{};
  std::array<double, 3> eye_{};
};

} // namespace

void OpenSea::draw(const psx::present::EmitMemory &memory, std::uint32_t header, const ShoreWater &shore) {
  // The sun sees only what stands in the field.
  if (memory.core().shadowScenes.lighting()) {
    return;
  }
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
  painter.farSea();
  painter.nearSea();
}

} // namespace tomba::render

// game/render/open_sea.cpp — OpenSea. See open_sea.h.
#include "open_sea.h"

#include "camera_lattice.h"
#include "core.h"
#include "gp0_primitive_decode.h"
#include "gte_control.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "view_clip.h"
#include "wide_window.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

namespace tomba::render {
namespace {

constexpr std::uint32_t kBackdropBucket = 0x7FFu;
constexpr std::uint32_t kSite = 0x80115598u; // the grid emitter the sea stands in for

struct Colour {
  double r, g, b;
};
// The backdrop's sky palette (CLUT (1008,250)): index 0 at the horizon, 15 at the zenith.
constexpr Colour kHaze{216.0, 224.0, 240.0};
constexpr Colour kZenith{32.0, 56.0, 152.0};
// The backdrop's open-sea colour (CLUT (1008,253) index 4).
constexpr Colour kSea{16.0, 152.0, 224.0};

struct Layer {
  double y; // world Y, down
  std::uint16_t texPage;
  std::uint16_t clut;
  double u0, v0, u1, v1; // one tile of the texture
};
constexpr Layer kSeabed{640.0, 0x000E, 0x3A7F, 176.0, 208.0, 222.0, 255.0};
constexpr Layer kSurface{-128.0, 0x002F, 0x3AFF, 0.0, 72.0, 62.0, 135.0};
constexpr std::uint32_t kAdditiveMode = 0xE100002Fu; // draw mode: the surface's page, B+F

// World units a texture tile spans, about the shore records' own.
constexpr double kTile = 576.0;
// The textured sea's detail fades between these distances from the eye.
constexpr double kDetailStart = 8.0 * kTile;
constexpr double kDetailEnd = 15.0 * kTile;
// The flat sea: rings around the eye from inside the detail's end out to where its colour is the haze, each ring
// kRingGrowth times the last one's radius, in kRingSegments.
constexpr double kHazeEnd = 320.0 * kTile;
constexpr double kRingGrowth = 1.5;
constexpr int kRingSegments = 48;
// Modulation of a texture as drawn (0x80 is the texel's own colour).
constexpr double kSeabedShade = 128.0;
constexpr double kSurfaceShadeMin = 48.0;
constexpr double kSurfaceShadeMax = 128.0;
// Elevation (radians) at which the sky has shaded fully to the zenith colour.
constexpr double kZenithElevation = 0.35;
constexpr int kSkyBands = 8;

double smoothstep(double from, double to, double x) {
  const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
  return t * t * (3.0 - 2.0 * t);
}

Colour mix(const Colour &a, const Colour &b, double t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

Colour scaled(const Colour &c, double s) {
  return {c.r * s, c.g * s, c.b * s};
}

std::uint32_t rgb(double r, double g, double b) {
  const auto channel = [](double v) {
    return static_cast<std::uint32_t>(std::clamp(std::lround(v), 0L, 255L));
  };
  return channel(r) | (channel(g) << 8u) | (channel(b) << 16u);
}

// A lattice corner's surface shade: the shore records vary theirs per corner.
double surfaceShade(std::int64_t i, std::int64_t k) {
  std::uint32_t h = static_cast<std::uint32_t>(i * 73856093LL) ^ static_cast<std::uint32_t>(k * 19349663LL);
  h ^= h >> 13u;
  h *= 0x5BD1E995u;
  h ^= h >> 15u;
  return kSurfaceShadeMin + (kSurfaceShadeMax - kSurfaceShadeMin) * static_cast<double>(h & 0xFFu) / 255.0;
}

class Painter {
public:
  Painter(const psx::present::EmitMemory &memory, std::uint32_t header)
      : core_(memory.core()), gte_(core_.gte()), root_(OrderingTable::active(memory).slot(kBackdropBucket)),
        header_(header) {
    const psx::present::CullWindow window = tomba::wide_window::drawWindow(&core_);
    columns_ = {static_cast<double>(window.left), static_cast<double>(window.right)};
    h_ = static_cast<double>(gte_.readControl(psx::gte::kH) & 0xFFFFu);
    ofx_ = static_cast<double>(static_cast<std::int32_t>(gte_.readControl(psx::gte::kOfx))) / 65536.0;
    ofy_ = static_cast<double>(static_cast<std::int32_t>(gte_.readControl(psx::gte::kOfy))) / 65536.0;
    rotation_ = psx::present::rotationMatrix(gte_.storeRotation());
    std::array<double, 3> t{};
    for (std::size_t i = 0; i < t.size(); ++i) {
      t[i] = static_cast<double>(static_cast<std::int32_t>(gte_.readControl(psx::gte::kTranslationX + i)));
    }
    // The eye in world space: -R^T T.
    for (std::size_t c = 0; c < 3; ++c) {
      eye_[c] = -(rotation_[0][c] * t[0] + rotation_[1][c] * t[1] + rotation_[2][c] * t[2]);
    }
  }

  void sky() {
    // Rows of the screen's horizon at the window's edges, and bands above it by elevation.
    const double left = columns_.left - 1.0;
    const double right = columns_.right + 1.0;
    const std::array<double, 2> horizon{horizonRow(left), horizonRow(right)};
    const double top = std::min({-1.0, horizon[0], horizon[1]}) - 1.0;
    const double bottom = std::max({241.0, horizon[0], horizon[1]}) + 1.0;
    const double span = std::max(horizon[0], horizon[1]) - top;
    for (int band = 0; band < kSkyBands; ++band) {
      const auto rise = [&](int b) {
        const double f = static_cast<double>(b) / kSkyBands;
        return span * f * f;
      };
      const double lower = rise(band);
      const double upper = band + 1 == kSkyBands ? span + 1.0 : rise(band + 1);
      screenPolygon({{left, horizon[0] - upper},
                     {right, horizon[1] - upper},
                     {right, horizon[1] - lower},
                     {left, horizon[0] - lower}});
    }
    screenPolygon({{left, horizon[0]}, {right, horizon[1]}, {right, bottom}, {left, bottom}});
  }

  void farSea() {
    const double step = 2.0 * std::numbers::pi / kRingSegments;
    const double first = kDetailEnd - kTile;
    const auto rings = static_cast<int>(std::ceil(std::log(kHazeEnd / first) / std::log(kRingGrowth)));
    for (int ring = 0; ring < rings; ++ring) {
      const double inner = first * std::pow(kRingGrowth, ring);
      const double outer = inner * kRingGrowth;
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
        flat({at(inner, a0, near), at(outer, a0, far), at(outer, a1, far), at(inner, a1, near)}, false);
      }
    }
  }

  void nearSea() {
    // The tiles the detail reaches.
    const auto reach = static_cast<std::int64_t>(std::ceil(kDetailEnd / kTile));
    const auto ci = static_cast<std::int64_t>(std::floor(eye_[0] / kTile));
    const auto ck = static_cast<std::int64_t>(std::floor(eye_[2] / kTile));
    std::vector<Tile> tiles;
    for (std::int64_t k = ck - reach; k <= ck + reach; ++k) {
      for (std::int64_t i = ci - reach; i <= ci + reach; ++i) {
        bool detailed = false;
        for (const auto &[x, z] : tileCorners({i, k})) {
          detailed = detailed || detail(x, z) > 0.0;
        }
        if (detailed) {
          tiles.push_back({i, k});
        }
      }
    }
    for (const Tile &tile : tiles) {
      textured(tile, kSeabed);
    }
    insert(std::array<std::uint32_t, 1>{kAdditiveMode}, {});
    for (const Tile &tile : tiles) {
      fade(tile);
    }
    for (const Tile &tile : tiles) {
      textured(tile, kSurface);
    }
  }

private:
  struct Tile {
    std::int64_t i, k;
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

  // The sea's colour with its detail gone: the backdrop's sea, hazing toward the horizon.
  [[nodiscard]] static Colour seaColour(double d) {
    return mix(kSea, kHaze, std::sqrt(std::clamp((d - kDetailEnd) / (kHazeEnd - kDetailEnd), 0.0, 1.0)));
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

  // The sky's colour along the view ray through screen point (x, y).
  [[nodiscard]] Colour skyColour(double x, double y) const {
    const std::array<double, 3> v{x - ofx_, y - ofy_, h_};
    std::array<double, 3> w{};
    for (std::size_t c = 0; c < 3; ++c) {
      w[c] = rotation_[0][c] * v[0] + rotation_[1][c] * v[1] + rotation_[2][c] * v[2];
    }
    const double elevation = std::atan2(-w[1], std::hypot(w[0], w[2]));
    return mix(kHaze, kZenith, smoothstep(0.0, kZenithElevation, elevation));
  }

  // A screen-space polygon at the projection plane; above the horizon it is sky, below it the far haze.
  void screenPolygon(std::initializer_list<ScreenPoint> points) {
    std::vector<ClipPoint> polygon;
    for (const ScreenPoint &p : points) {
      const double above = horizonRow(p.x) - p.y;
      const Colour c = above >= 0.0 ? skyColour(p.x, p.y) : kHaze;
      polygon.push_back({0.0, 0.0, 0.0, 0.0, 0.0, c.r, c.g, c.b, (p.x - ofx_), (p.y - ofy_), h_});
    }
    emitFlat(ViewClip::visible(gte_, std::move(polygon), columns_), false);
  }

  // A world polygon on the sea plane in its vertex colours.
  void flat(std::vector<ClipPoint> polygon, bool additive) {
    emitFlat(ViewClip::visible(gte_, ViewClip::placeExact(gte_, std::move(polygon)), columns_), additive);
  }

  // The tile's share of the sea colour its detail has faded into, added over the darkened seabed.
  void fade(const Tile &tile) {
    std::vector<ClipPoint> polygon;
    bool any = false;
    for (const auto &[x, z] : tileCorners(tile)) {
      const double f = 1.0 - detail(x, z);
      any = any || f > 0.0;
      const Colour c = scaled(seaColour(distance(x, z)), f);
      polygon.push_back({x, kSurface.y, z, 0.0, 0.0, c.r, c.g, c.b, 0.0, 0.0, 0.0});
    }
    if (any) {
      flat(std::move(polygon), true);
    }
  }

  [[nodiscard]] static std::array<std::array<double, 2>, 4> tileCorners(const Tile &tile) {
    return corners(static_cast<double>(tile.i) * kTile, static_cast<double>(tile.k) * kTile, kTile);
  }

  void textured(const Tile &tile, const Layer &layer) {
    const bool surface = &layer == &kSurface;
    const std::array<std::array<double, 2>, 4> uv{
        {{layer.u0, layer.v0}, {layer.u1, layer.v0}, {layer.u1, layer.v1}, {layer.u0, layer.v1}}};
    const std::array<std::array<std::int64_t, 2>, 4> lattice{
        {{tile.i, tile.k}, {tile.i + 1, tile.k}, {tile.i + 1, tile.k + 1}, {tile.i, tile.k + 1}}};
    std::vector<ClipPoint> polygon;
    bool any = false;
    const auto cs = tileCorners(tile);
    for (std::size_t n = 0; n < cs.size(); ++n) {
      const auto [x, z] = cs[n];
      const double d = detail(x, z);
      any = any || d > 0.0;
      const double shade = d * (surface ? surfaceShade(lattice[n][0], lattice[n][1]) : kSeabedShade);
      polygon.push_back({x, layer.y, z, uv[n][0], uv[n][1], shade, shade, shade, 0.0, 0.0, 0.0});
    }
    if (!any) {
      return;
    }
    const std::vector<ClipPoint> shown =
        ViewClip::visible(gte_, ViewClip::placeExact(gte_, std::move(polygon)), columns_);
    for (std::size_t n = 1; n + 1 < shown.size(); ++n) {
      const std::array<const ClipPoint *, 3> tri{&shown[0], &shown[n], &shown[n + 1]};
      psx::gpu::PacketBuffer<9> packet;
      const std::uint32_t code = surface ? 0x36u : 0x34u;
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

  [[nodiscard]] psx::gte::ProjectedVertex vertex(const ClipPoint &p) const {
    const ViewClip::Screen s = ViewClip::screen(gte_, p);
    return psx::gte::ProjectedVertex::nearest(
        {static_cast<float>(s.x), static_cast<float>(s.y), static_cast<float>(p.viewZ), 0.0f, 0u});
  }

  void emitFlat(const std::vector<ClipPoint> &shown, bool additive) {
    const std::uint32_t code = additive ? 0x32u : 0x30u;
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
  void insert(std::span<const std::uint32_t> words, std::span<const psx::gte::WordPlace> places) {
    core_.hostPackets.insertBefore(core_, root_, header_, {words, places}, kSite);
  }

  Core &core_;
  psx::cpu::Gte &gte_;
  std::uint32_t root_;
  std::uint32_t header_;
  ViewClip::Columns columns_{};
  double h_ = 0.0;
  double ofx_ = 0.0;
  double ofy_ = 0.0;
  lucent::rotation::Matrix3 rotation_{};
  std::array<double, 3> eye_{};
};

} // namespace

void OpenSea::draw(const psx::present::EmitMemory &memory, std::uint32_t header) {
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
  Painter painter(memory, header);
  painter.sky();
  painter.farSea();
  painter.nearSea();
}

} // namespace tomba::render

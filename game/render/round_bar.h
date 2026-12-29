// game/render/round_bar.h — RoundBars: round bars for the solid objects (plan 0071), built from
// shaded POLY_FT4s through a guest's quad projection (QuadRtptSubmit) under the object's GTE rotation, linked into the
// guest's packet pool (flat, the guest's POLY_FT4) or, for geometry the pool has no room for, inserted after their OT
// slots as host packets (Gouraud POLY_GT4s).
#pragma once

#include "emit_memory.h"
#include "math/vec3.h"
#include "screen_cull.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace psx::cpu {
class Gte;
}

namespace tomba::render {

// A quad of art on a texture page: its four corners' UVs (u | v << 8, corner order).
struct BarArt {
  std::uint16_t page = 0;
  std::uint16_t clut = 0;
  std::array<std::uint16_t, 4> uv{};
  // Untextured instead: a bare metal, its colour from `dark` side-on to `bright` facing the eye.
  struct Metal {
    std::array<std::uint8_t, 3> dark{};
    std::array<std::uint8_t, 3> bright{};
  };
  std::optional<Metal> metal;

  // The texel at (s, t) across the four corners.
  [[nodiscard]] std::uint16_t texel(double s, double t) const;
};

// Iron: dark side-on to bright steel facing the eye.
inline constexpr BarArt::Metal kIron{.dark = {0x2E, 0x30, 0x34}, .bright = {0xB0, 0xB4, 0xBC}};

// Where a bar's surface reads `art`: s across the half facing the eye, t along it, again every `repeat` units (0:
// once).
struct BarSpan {
  double s0 = 0.0;
  double s1 = 1.0;
  double t0 = 0.0;
  double t1 = 1.0;
  double repeat = 0.0;
  // The light along a tube, from its base to its far end.
  std::array<double, 2> light{1.0, 1.0};
};

// The GTE's rotation and translation, as the frame of the object they draw.
struct GteFrame {
  std::array<math::Vec3, 3> rotation{};
  math::Vec3 translation{};

  [[nodiscard]] static GteFrame read(psx::cpu::Gte &gte);
  // A view-space direction in the object's frame.
  [[nodiscard]] math::Vec3 toLocal(const math::Vec3 &view) const;
  // The eye in the object's frame.
  [[nodiscard]] math::Vec3 eye() const;
};

// A round bar's sides, measured as angles from the side facing the eye (0) round to the back (±pi).
struct RoundSides {
  static constexpr int kDefault = 8;

  // Edge `j` of `sides`, counted from the back.
  [[nodiscard]] static double edge(int j, int sides);
  // How lit a side at angle `a` is, the back half as dim as the edge.
  [[nodiscard]] static double light(double a);
  // Where angle `a` falls across the art, 0..1 over the half facing the eye.
  [[nodiscard]] static double across(double a);
};

class RoundBars {
public:
  // The guest's place for one quad: a POLY_FT4 template, its four corners (8 bytes each), the stack the submit
  // scratches below, the OT.
  struct Place {
    std::uint32_t templateAt = 0;
    std::uint32_t cornersAt = 0;
    std::uint32_t sp = 0;
    std::uint32_t ot = 0;
  };

  static constexpr std::uint8_t kNeutral = 0x80;

  // `hostSite`: each quad goes to the host packets as that guest function's draw; none: into the guest's pool.
  RoundBars(const psx::present::EmitMemory &memory,
            const Place &place,
            const psx::present::ScreenCull &visible,
            const math::Vec3 &eye,
            std::optional<std::uint32_t> hostSite = std::nullopt);
  ~RoundBars();
  RoundBars(const RoundBars &) = delete;
  RoundBars &operator=(const RoundBars &) = delete;

  // The guest's depth cue: every corner's colour goes toward `far` with its view depth, all the way at kWhole, or by
  // `share` wherever it stands.
  struct Cue {
    static constexpr double kWhole = 4.0 * 4096.0;
    math::Vec3 far{};
    std::optional<double> share;
  };
  std::optional<Cue> cue;

  std::uint32_t bias = 0;                                         // the submit's bucket bias
  std::array<std::uint8_t, 3> tint{kNeutral, kNeutral, kNeutral}; // the colour a fully lit face takes
  int sides = RoundSides::kDefault; // around a whole bar; the half facing the eye is drawn

  // Whether `quads` more fit the host packets.
  [[nodiscard]] bool hostFits(int quads) const;

  // A round bar from `base` along unit `axis` for `length`; `capped` closes its far end when the eye sees it; held as
  // path()'s are, at the bias it is held at.
  void tube(const BarArt &art,
            const BarSpan &span,
            const math::Vec3 &base,
            const math::Vec3 &axis,
            double length,
            double radius,
            bool capped = false) const;
  enum class PathEnd : std::uint8_t {
    Open,
    Capped, // the last point's section filled when the eye sees it
  };
  // A round bar of `radius` swept through `points` in turn as one surface, each joint's section halfway between its
  // two runs: its sides facing the eye are held for flush().
  void path(const BarArt &art,
            const BarSpan &span,
            std::span<const math::Vec3> points,
            double radius,
            PathEnd end = PathEnd::Open) const;
  // One flat quad of `art`, its UVs and light the corners'; held as path()'s sides are.
  void face(const BarArt &art, const std::array<math::Vec3, 4> &at, const std::array<double, 4> &light) const;
  // The held sides drawn back to front, or none and false when the host packets have no room for them all.
  bool flush() const;
  // Corner `i` of the place's quad, and the quad submitted as the template stands (the place's own in the guest's
  // pool, a host-only POLY_GT4 for host packets).
  void corner(std::uint32_t i, const math::Vec3 &p) const;
  void submit() const {
    submit(bias, true);
  }
  [[nodiscard]] const Place &place() const {
    return mPlace;
  }
  [[nodiscard]] const psx::present::EmitMemory &memory() const {
    return mMemory;
  }

private:
  std::unique_ptr<psx::present::HostMemory> mHost; // the template, corners and submit frame of a host quad
  psx::present::EmitMemory mGuest;
  psx::present::EmitMemory mMemory;
  std::optional<std::uint32_t> mHostSite;
  Place mPlace;
  std::uint32_t mTemplate = 0;
  struct Face {
    BarArt art;
    std::array<math::Vec3, 4> at;
    std::array<std::array<double, 2>, 4> st;
    std::array<double, 4> light;
    double depth = 0.0;
    std::uint32_t bias = 0;
  };
  mutable std::vector<Face> mHeld;

  // The part of a bar the GTE projects, in units along it: a corner nearer than half the projection distance or far off
  // the screen refuses its whole quad, so a long bar is cut there.
  struct Run {
    double from = 0.0;
    double to = 0.0;
  };
  [[nodiscard]] Run projectableRun(const math::Vec3 &base, const math::Vec3 &axis, double length, double radius) const;
  // The filled section of a bar at `end`, seen from past it along `axis`.
  void cap(const BarArt &art, const math::Vec3 &end, const math::Vec3 &axis, double radius) const;
  void hold(const BarArt &art,
            const std::array<math::Vec3, 4> &at,
            const std::array<std::array<double, 2>, 4> &st,
            const std::array<double, 4> &light) const;
  // One textured quad, its corners in the guest's Z order with their (s, t) on its art and their light: Gouraud as
  // host packets, flat at the corners' mean in the guest's pool.
  void quad(const Face &face) const;
  void submit(std::uint32_t at, bool textured) const;
  // `colour` as the cue leaves it at `at`.
  [[nodiscard]] math::Vec3 cued(const math::Vec3 &colour, const math::Vec3 &at) const;
  psx::present::ScreenCull mVisible;
  math::Vec3 mEye;
};

} // namespace tomba::render

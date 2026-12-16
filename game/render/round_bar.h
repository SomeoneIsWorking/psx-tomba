// game/render/round_bar.h — RoundBars: round bars and chain-link rings for the solid objects (plan 0071), built from
// shaded POLY_FT4s through a guest's quad projection (QuadRtptSubmit) under the object's GTE rotation, linked into the
// guest's packet pool or, for geometry the pool has no room for, inserted after their OT slots as host packets.
#pragma once

#include "emit_memory.h"
#include "math/vec3.h"
#include "screen_cull.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace psx::cpu {
class Gte;
}

namespace tomba::render {

// A quad of art on a texture page: its four corners' UVs (u | v << 8, corner order).
struct BarArt {
  std::uint16_t page = 0;
  std::uint16_t clut = 0;
  std::array<std::uint16_t, 4> uv{};

  // The texel at (s, t) across the four corners.
  [[nodiscard]] std::uint16_t texel(double s, double t) const;
};

// Where a bar's surface reads `art`: s across the half facing the eye, t along it, again every `repeat` units (0:
// once).
struct BarSpan {
  double s0 = 0.0;
  double s1 = 1.0;
  double t0 = 0.0;
  double t1 = 1.0;
  double repeat = 0.0;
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

  std::uint32_t bias = 0;                                         // the submit's bucket bias
  std::array<std::uint8_t, 3> tint{kNeutral, kNeutral, kNeutral}; // the colour a fully lit face takes
  int sides = RoundSides::kDefault; // around a whole bar; the half facing the eye is drawn

  // The most quads tube() links for a bar of `length`, and ring() for one ring; whether `quads` more fit the host
  // packets.
  [[nodiscard]] int tubeQuads(const BarSpan &span, double length, bool capped = false) const;
  [[nodiscard]] int ringQuads() const;
  [[nodiscard]] bool hostFits(int quads) const;

  // One shaded textured quad, its corners in the guest's Z order with their (s, t) on `art`.
  void quad(const BarArt &art,
            const std::array<math::Vec3, 4> &at,
            const std::array<std::array<double, 2>, 4> &st,
            double shade) const;
  // A round bar from `base` along unit `axis` for `length`; `capped` closes its far end when the eye sees it.
  void tube(const BarArt &art,
            const BarSpan &span,
            const math::Vec3 &base,
            const math::Vec3 &axis,
            double length,
            double radius,
            bool capped = false) const;
  // A chain link: a ring of round wire `wire` thick at `centre`, `length` long along unit `axis` and `width` wide in
  // the plane whose unit normal is `normal`, its ends rounded.
  void ring(const BarArt &art,
            const BarSpan &span,
            const math::Vec3 &centre,
            const math::Vec3 &axis,
            const math::Vec3 &normal,
            double length,
            double width,
            double wire) const;

  // Corner `i` of the place's quad, and the quad submitted as the template stands.
  void corner(std::uint32_t i, const math::Vec3 &p) const;
  void submit() const;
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
  psx::present::ScreenCull mVisible;
  math::Vec3 mEye;
};

} // namespace tomba::render

// game/render/link_mesh.h — LinkMesh: a chain's round iron links (plan 0071), each one ring of round wire projected
// once per corner and drawn as Gouraud POLY_G4 host packets in one OT slot, with fewer sides as it gets smaller on
// screen (issue 0148).
#pragma once

#include "math/vec3.h"
#include "round_bar.h"
#include "screen_cull.h"

#include <array>
#include <cstdint>

struct Core;

namespace tomba::render {

class LinkMesh {
public:
  // One link: `length` long along unit `axis`, `width` wide along unit `across`, of round wire of radius `wire`.
  struct Link {
    math::Vec3 centre{};
    math::Vec3 axis{};
    math::Vec3 across{};
    double length = 0.0;
    double width = 0.0;
    double wire = 0.0;
  };

  // Under the object's transform the GTE holds now. `ot`: the table's base; `bias`: added to a link's depth before its
  // bucket; `tint`: the colour a neutral face takes; `site`: the draw site of every packet.
  LinkMesh(Core &core,
           const psx::present::ScreenCull &visible,
           std::uint32_t ot,
           std::int32_t bias,
           const std::array<std::uint8_t, 3> &tint,
           std::uint32_t site);

  // Nothing for a link out of the draw window, the OT's depth range or the space left in the host packets.
  void draw(const Link &link) const;

private:
  struct Projected {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
  };
  // In front of the eye only.
  [[nodiscard]] Projected project(const math::Vec3 &local) const;
  [[nodiscard]] std::uint32_t metal(double facing) const;

  Core &mCore;
  psx::present::ScreenCull mVisible;
  std::uint32_t mOt;
  std::int32_t mBias;
  std::array<double, 3> mTint{};
  std::uint32_t mSite;
  GteFrame mFrame;
  math::Vec3 mEye;
  double mFocal;
  double mCentreX;
  double mCentreY;
  double mDepthScale; // of a view depth to AVSZ4's OTZ
};

} // namespace tomba::render

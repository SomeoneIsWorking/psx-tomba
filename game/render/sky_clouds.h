// game/render/sky_clouds.h — the backdrop grid's cloud sprites as 3D puffs over the real sky (plan 0061).
//
// The grid's panorama lies at infinity: its scroll is the camera's yaw and pitch (tomba2-decomp
// `docs/notes/field-tile-grid.md`), so each map cell stands at one world direction. Its painted horizon (the top of the
// first row the sea's palette cycle animates) stands below level, the sea's horizon dip the sky op curves the sea
// to. Each run of cloud cells in the sky rows (the cells that differ from their row's plain sky) becomes one puff of
// the run's width and height, its underside at the run's lowest edge measured up from the painted horizon, far out from
// the middle of the field's ground map, so the blended camera's moves show parallax; the high band's (palette 0) thin,
// the low cumulus dense. The puffs drift round that middle by the frame tick, one panorama repeat over the tick's wrap,
// so the drift carries over it.
#pragma once

#include "emit_memory.h"
#include "frame_record.h"

#include <cstdint>

namespace tomba::render {

class SkyClouds {
public:
  // The eye this frame: its height over the sea (world units), and the projection's focal length and centre row.
  struct View {
    double eyeHeight;
    double focal;
    double centreY;
  };
  struct Sky {
    psx::present::SkyScene scene; // the puffs, in sky space (world X and Z, Y up from the sea under the eye)
    double horizonDip = 0.0;      // radians the painted horizon stands below level
  };
  // Grid `node`'s sky at frame tick `ticks`.
  static Sky read(const psx::present::EmitMemory &memory, std::uint32_t node, double ticks, const View &view);
};

} // namespace tomba::render

// game/render/sky_clouds.h — the backdrop grid's cloud sprites as 3D puffs over the real sky (plan 0061).
//
// The grid's panorama lies at infinity: its scroll is the camera's yaw and pitch (tomba2-decomp
// `docs/notes/field-tile-grid.md`), so each map cell stands at one world direction. Each run of cloud cells in the sky
// rows (above the first row the sea's palette cycle animates; the cells that differ from their row's plain sky) becomes
// one puff of the run's width and height, its underside at the run's lowest edge measured up from the painted horizon,
// far out from the middle of the field's ground map, so the blended camera's moves show parallax. The puffs drift round
// that middle by the frame tick, one panorama repeat over the tick's wrap, so the drift carries over it.
#pragma once

#include "emit_memory.h"
#include "frame_record.h"

#include <array>
#include <cstdint>

namespace tomba::render {

class SkyClouds {
public:
  // The clouds of grid `node`'s map in sky space (world X and Z, Y up from the sea) at frame tick `ticks`.
  static psx::present::SkyScene scene(const psx::present::EmitMemory &memory, std::uint32_t node, double ticks);
};

} // namespace tomba::render

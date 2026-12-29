// game/render/area_depth.cpp — AreaDepth, see area_depth.h.
#include "area_depth.h"

#include "core.h"
#include "depth_test.h"
#include "render/overlay_ground_gt3gt4.h"

#include <array>
#include <cstdint>

namespace tomba::render {

namespace {

// The functions whose projections A01's opaque polygons carry: the scenery walker and the object drawer, and the
// GT3/GT4 leaves they draw through: lit (by the lamp), sway and scroll, cue, and the drawer's own cue pair.
constexpr std::array<std::uint32_t, 10> kMine{0x80132358u,
                                              0x80132DC0u,
                                              0x801316A8u,
                                              0x80131BB0u,
                                              0x80130838u,
                                              0x80130D9Cu,
                                              0x8012F8D8u,
                                              0x8013000Cu,
                                              0x80132690u,
                                              0x801329C4u};

} // namespace

void AreaDepth::mark(Core &core) {
  for (const std::uint32_t site : kMine) {
    core.depthTest.mark(site, psx::present::DepthOrder::Polygon, OverlayGroundGt3Gt4::kBucketDepth);
  }
}

} // namespace tomba::render

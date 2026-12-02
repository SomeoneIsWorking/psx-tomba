// game/render/rope_bridge_draw.cpp — FUN_801341E8 (A00): the bridge mesh, then its four ropes.
#include "rope_bridge_draw.h"

#include "core.h"
#include "guest_call.h"
#include "render.h"
#include "world/tomba_sector.h"

namespace tomba {

namespace {

constexpr std::uint32_t kBody = 0x801341E8u;
constexpr std::uint32_t kWalkReturn = 0x8003BDD4u;
// The body's own jal to FUN_8003CCA4 returns here.
constexpr std::uint32_t kMeshReturn = 0x80134250u;
constexpr std::uint32_t kPlayerX = 0x1F800160u; // s16
constexpr std::uint8_t kGatedSector = 1;
constexpr std::int16_t kShownFromX = 0x2A95;

} // namespace

void RopeBridgeDraw::draw(Core &core, Render &render, std::uint32_t node) {
  // The body draws the mesh itself except here.
  if (core.mem_r8(kTombaSector) == kGatedSector && core.mem_r16s(kPlayerX) < kShownFromX) {
    core.r[31] = kMeshReturn;
    core.r[4] = node;
    render.perObjRenderDispatch();
  }
  core.r[31] = kWalkReturn;
  core.r[4] = node;
  psx::cpu::callGuestNow(core, "RopeBridgeDraw", kBody);
}

} // namespace tomba

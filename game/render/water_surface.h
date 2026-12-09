// game/render/water_surface.h — WaterSurface: the game's water surface records drawn finer, swelling and lit (plan
// 0075).
#pragma once

#include "emit_memory.h"
#include "frame_record.h"
#include "gp0_primitive_decode.h"
#include "overlay_ground_gt3gt4.h"
#include "replay_clock.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>

namespace tomba::render {

// A water surface is records the entity loop's ground emitter or A08's field-object pair lists (tomba2-decomp
// docs/notes/water-surfaces.md): B+F on a water page in a CLUT row the area's palette cycle animates. A water or foam record stays the guest's one packet, shaded
// per pixel by record.frag on its plane, or a bent quad's two (psx::present::SurfaceScene): lit by the slope of waves
// of world x, z and the frame tick, pinned where the record's shade fades to the patch's rim, water with the record's
// tile again on a drifting world lattice at about half its scale over it. A fall flows: its tile carried down it in
// two layers, the record split only where the tile wraps. A record too steep for a plane is drawn as a swelling lattice
// of cells in its own ordering-table slot, the guest's packet the first cell.
// Splashes and Tomba's entry and wake ring out from where they met the water, in the shade's swell.
class WaterSurface {
public:
  // The leaves that list water records: the ground emitter's copies, a field-object pair whose walker loads the
  // scene camera (A08's 0x8012A7CC) and scrolls the records' UVs into the packet, or an area's unlit model pair under
  // its scenery walker, which loads the scene camera and walks the ground map (A06 0x8013CD34, A0D 0x80113628, A0E
  // 0x80114320).
  enum class Source : std::uint8_t { Ground, FieldObject, UnlitModel };
  struct Draw {
    std::uint32_t record; // the GT3 or GT4 record, world-space under the scene camera
    bool quad;
    std::uint32_t packet; // its packet, linked into the ordering table at `ot`
    std::uint32_t ot;
  };
  // Whether `record`, listed by `source`, is a water surface of the resident area.
  [[nodiscard]] static bool isSurface(const psx::present::EmitMemory &memory, std::uint32_t record, Source source);
  // Whether better water draws a walker's records: the setting is on, the walk is the guest's, and the GTE holds the
  // scene camera (0x1F8000F8 in control registers 0-7), so the records are world-space.
  [[nodiscard]] static bool drawsUnderSceneCamera(const psx::present::EmitMemory &memory);
  // The record drawn as better water in place of its packet; `isSurface` named it for `source`.
  void draw(const psx::present::EmitMemory &memory, const Draw &draw, Source source);

  // At a frame boundary: the ripples of what met the water since the last (plan 0075 step 4).
  void sync(Core &core);

  // A host packet of a level water surface: drawn after (or before) `node` in the walk of the table at `ot`, as
  // `site`'s draw.
  struct Hosted {
    std::uint32_t ot;
    std::uint32_t node;
    bool after;
    std::uint32_t site;
  };
  // A level surface at world Y `height`, the caustic layer's tile `causticTexels` (u0, v0, u1, v1), shared as water.
  [[nodiscard]] static psx::present::SurfacePolygon level(double height, std::array<std::uint8_t, 4> causticTexels);
  // `packet` inserted as `hosted` says, shaded per pixel on `plane` under the walk's scene (OpenSea's near water).
  void shadeHosted(const psx::present::EmitMemory &memory,
                  const Hosted &hosted,
                  const psx::present::SurfacePolygon &plane,
                  psx::gpu::PacketView packet);

private:
  // The walk's scene before the root of the table at `ot`, once a walk.
  void scene(Core &core, std::uint32_t ot, std::uint32_t root);
  // The record's packet as the surface `plane`, after the walk's scene.
  void shade(const psx::present::EmitMemory &memory, const Draw &draw, const psx::present::SurfacePolygon &plane);

  // A ripple spreading from world (x, z) since frame tick `start`.
  struct Ripple {
    float x = 0.0F;
    float z = 0.0F;
    std::uint16_t start = 0;
    float amplitude = 0.0F; // 0: none
  };
  void addRipple(const Ripple &ripple);
  [[nodiscard]] psx::present::SurfaceScene sceneAt(Core &core, double ticks) const;

  ReplayClock clock_{kFrameTick};
  std::array<Ripple, psx::present::SurfaceScene::kRipples> ripples_{};
  std::size_t nextRipple_ = 0;           // the slot the next ripple takes, the oldest's
  std::bitset<64> splashes_;             // the effect nodes that were live splashes at the last sync
  bool tombaInWater_ = false;            // Tomba swam or fell in at the last sync
  std::uint16_t lastWake_ = 0;           // the tick of his last wake ripple
  std::array<std::int16_t, 2> wakeAt_{}; // where it was
  // The host packets' revision and the table the last scene went into.
  std::uint64_t sceneRevision_ = ~std::uint64_t{0};
  std::uint32_t sceneTable_ = 0;
};

} // namespace tomba::render

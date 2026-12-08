// game/render/water_surface.h — WaterSurface: the game's water surface records drawn finer, swelling and lit (plan
// 0075).
#pragma once

#include "emit_memory.h"
#include "frame_record.h"
#include "gp0_primitive_decode.h"
#include "overlay_ground_gt3gt4.h"
#include "replay_clock.h"

#include <array>
#include <cstdint>

namespace tomba::render {

// A water surface is ground records the entity loop lists (tomba2-decomp docs/notes/water-surfaces.md): B+F on page
// (960,0) in a CLUT row the area's palette cycle animates. A water or foam record stays the guest's one packet, shaded
// per pixel by record.frag on its plane, or a bent quad's two (psx::present::SurfaceScene): lit by the slope of waves
// of world x, z and the frame tick, pinned where the record's shade fades to the patch's rim, water with the record's
// tile again on a drifting world lattice at about half its scale over it. A fall flows: its tile carried down it in
// two layers, the record split only where the tile wraps. A record too steep for a plane is drawn as a swelling lattice
// of cells in its own ordering-table slot, the guest's packet the first cell.
class WaterSurface {
public:
  // The leaves that list water records: the ground emitter's copies, or a field-object pair whose walker loads the
  // scene camera (A08's 0x8012A7CC) and scrolls the records' UVs into the packet.
  enum class Source : std::uint8_t { Ground, FieldObject };
  struct Draw {
    std::uint32_t record; // the GT3 or GT4 record, world-space under the scene camera
    bool quad;
    std::uint32_t packet; // its packet, linked into the ordering table at `ot`
    std::uint32_t ot;
  };
  // Whether `record`, listed by `source`, is a water surface of the resident area.
  [[nodiscard]] static bool isSurface(const psx::present::EmitMemory &memory, std::uint32_t record, Source source);
  // The record drawn as better water in place of its packet; `isSurface` named it for `source`.
  void draw(const psx::present::EmitMemory &memory, const Draw &draw, Source source);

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

  ReplayClock clock_{kFrameTick};
  // The host packets' revision and the table the last scene went into.
  std::uint64_t sceneRevision_ = ~std::uint64_t{0};
  std::uint32_t sceneTable_ = 0;
};

} // namespace tomba::render

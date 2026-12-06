// game/render/water_surface.h — WaterSurface: the game's water surface records drawn finer, swelling and lit (plan
// 0075).
#pragma once

#include "emit_memory.h"
#include "replay_clock.h"

#include <cstdint>

namespace tomba::render {

// A water surface is ground records the entity loop lists (tomba2-decomp docs/notes/water-surfaces.md): B+F on page
// (960,0) in a CLUT row the area's palette cycle animates. Each is drawn as a lattice of cells over its corners in its
// own ordering-table slot, the guest's packet the first cell; the lattice swells by waves of world x, z and the frame
// tick, pinned where the record's shade fades to the patch's rim, and each corner is lit by the wave's slope. Over it
// the record's tile again on a drifting world lattice at about half its scale, cut to the record, for a second scale.
class WaterSurface {
public:
  struct Draw {
    std::uint32_t record; // the ground GT3 or GT4 record
    bool quad;
    std::uint32_t packet; // its packet, linked into the ordering table at `ot`
    std::uint32_t ot;
  };
  // Whether `record` is a water surface of the resident area.
  [[nodiscard]] static bool isSurface(const psx::present::EmitMemory &memory, std::uint32_t record);
  // The lattice in place of the record's packet.
  void draw(const psx::present::EmitMemory &memory, const Draw &draw);

private:
  ReplayClock clock_{kFrameTick};
};

} // namespace tomba::render

// game/render/open_sea.h — the seaside field's sea to the horizon under a gradient sky, in place of the backdrop
// grid's painted panorama (plan 0061, ModSettings::seaAndSky).
//
// The sea is the shore's own water (tomba2-decomp `docs/notes/a00-sea-and-water.md`): the seabed at world Y 640 under
// the B+F caustic surface at Y -128, laid one texture tile a lattice cell around the camera. Their detail fades into
// the backdrop's sea colour by distance, and that colour into the sky's horizon haze; the sky shades by elevation from
// that haze to the backdrop's zenith. Everything is projected in float under the scene camera, so the replay's
// blended camera moves it, and drawn before the grid's draw mode packet in the background bucket.
#pragma once

#include "emit_memory.h"

#include <cstdint>

namespace tomba::render {

class OpenSea {
public:
  // Drawn just before `header`, the grid's draw mode packet at the head of the background bucket.
  static void draw(const psx::present::EmitMemory &memory, std::uint32_t header);
};

} // namespace tomba::render

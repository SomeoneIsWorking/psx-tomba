// game/render/open_sea.h — the seaside field's sea to the horizon under a gradient sky, in place of the backdrop
// grid's painted panorama (plan 0061, ModSettings::seaAndSky).
//
// The sea is a flat plane at the shore water's level (world Y -128, tomba2-decomp `docs/notes/a00-sea-and-water.md`)
// in the painted panorama's sea colour, hazing into its horizon colour with distance, with the shore water's B+F
// caustics added near the eye one texture tile a lattice cell; the sky shades by elevation from the horizon colour to
// the panorama's sky colour. Everything is projected in float under the scene camera, so the replay's blended camera
// moves it, and drawn before the grid's draw mode packet in the background bucket.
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

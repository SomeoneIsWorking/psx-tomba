// game/render/open_sea.h — the seaside field's sea to the horizon under a gradient sky, in place of the backdrop
// grid's painted panorama (plan 0061, ModSettings::seaAndSky).
//
// Near the eye the shore water continues past its records (tomba2-decomp `docs/notes/a00-sea-and-water.md`): its
// seabed at world Y 640 and its B+F caustics at Y -128, one texture tile a lattice cell, the caustics only as strong as
// the records there leave them (ShoreWater). With distance the seabed fades into the flat sea's colour. One screen
// quad psxport shades per pixel (psx::present::SkyShade, SkyScene) holds the rest: above the horizon its colour rising
// to the panorama's sky colour, the sun, and the grid's cloud sprites as 3D puffs (SkyClouds); below it the far sea,
// curving away so its horizon stands where the painted one did, the same colour by distance hazing into that horizon,
// under a chop that tilts the sky's reflection and the sun's glint.
// Everything is projected in float under the scene camera, so the replay's blended camera moves it, and drawn before
// the grid's draw mode packet in the background bucket, but for the continued caustics: they sort into the ground
// buckets as the records' own surface quads do, over the records' seabed where a near surface record was dropped
// (0127). With better water on too (plan 0075) those caustics take WaterSurface's per-pixel shade as a level surface.
#pragma once

#include "emit_memory.h"
#include "shore_water.h"

#include <cstdint>

class Core;

namespace tomba::render {

class OpenSea {
public:
  // Drawn just before `header`, the grid's draw mode packet at the head of the background bucket.
  static void draw(const psx::present::EmitMemory &memory, std::uint32_t header, ShoreWater &shore);
  // Its surface tiles read the depth the world's ground writes.
  static void markDepth(Core &core);
};

} // namespace tomba::render

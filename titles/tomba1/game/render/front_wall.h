// front_wall.h — the front wall of a Tomba! 1 room shown whole, carried on sideways under a widening (issue 0017).
//
// The mansion's rooms (area 4 sections 4 to 19) are one block each: a faceted stone wall facing the viewer with the
// room let into it. The wall is as wide as the 4:3 picture and ends on each side in a straight vertical line of free
// edges. From every such edge it goes on in its own plane as columns of facets, each with its own piece of the wall's
// stone tile and a colour of the facets near it, corners moved a little by a hash of their place.
// Approach and rules from Tombi-Decomp's port (afsenovilla, MIT, port2/runtime/ws_room3d.c).
#pragma once

#include "area_model_polygons.h"

#include <span>

namespace tomba1 {

class FrontWall {
public:
  // Adds to `block` the facets that carry the wall `reach` units past the end at the least x of `polygons`, which
  // hold x times `side`; returns how many, 0 when the model does not end in such a wall.
  static int carryOn(std::span<const ModelPolygon> polygons, int reach, int side, ModelBlock &block);
};

} // namespace tomba1

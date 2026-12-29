// game/render/room_sides.h — where a room's model ends beside the 4:3 picture, and the wide view stops.
#pragma once

#include "horizontal_margins.h"

class Core;

namespace tomba::render {

// A room built for the 4:3 picture alone ends just past one side of it, with nothing but black beyond (issue 0194). The
// view stops at that end and gives the columns to its other side, as Tomba! 1's RoomView does.
class RoomSides {
public:
  // The columns the view may reach beyond the buffer on each side, for the room Tomba is in and the scene camera.
  static psx::present::HorizontalMargins reach(Core &core);
};

} // namespace tomba::render

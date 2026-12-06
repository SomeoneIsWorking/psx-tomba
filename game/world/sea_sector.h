// game/world/sea_sector.h — SeaSector: A00's open sea as one more collision sector (plan 0068).
#pragma once

#include <cstdint>

class Core;

namespace tomba {

// The seaside field's sector table (tomba2-decomp docs/notes/collision-sectors.md) copied to RAM A00 leaves unused,
// with runs appended past the beach's x 3200 end and joined to it, their cells the drawn ground above the sea and water
// below, so Tomba jumps the fence onto the ledge, drops into the sea and swims along it under the game's own floor and
// swim code.
class SeaSector {
public:
  // Before Collision_areaInit (0x80048D3C) reads the area's table pointer.
  static void extend(Core &core);
  // At a frame boundary: the extension follows the setting while the area stands, whichever way it was entered. Off, it
  // waits until Tomba is out of the sea runs.
  static void sync(Core &core);
};

} // namespace tomba

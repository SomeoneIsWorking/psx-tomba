// game/player/hazard_fall.h — Tomba's hazard-floor falls: the death floor's substate and the pit void-out mod.
#pragma once

#include <cstdint>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

// G+4 == 2 is Tomba's hazard state, dispatched on G+5 by FUN_80067CA4. A hazard floor (floor attribute bit 0x8000)
// enters it from the area's own Tomba tick, or from the hit knockback FUN_80066878: water (0x100/0x200) as
// substate 4 (FUN_8006762C: one point of damage, the flounder, the fade, the respawn entry from FUN_800662D8), a
// death floor (0x700) as substate 5 (FUN_800678E8). Substate 5's step 0 zeroes vitality; the fall, the respawn
// pick and the reload request (0x800BF80D = 3) follow, and the field run turns that reload into the game over only
// because vitality is 0. Under the mod step 0 takes one point instead, so the same fall reloads at the picked entry.
class HazardFall {
public:
  // FUN_800678E8: substate 5; with ModSettings::pitVoidOut its step 0 damages instead of zeroing vitality.
  static void deathFloorStep(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

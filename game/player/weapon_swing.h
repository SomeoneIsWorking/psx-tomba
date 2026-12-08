// game/player/weapon_swing.h — the blackjack family's swing start FUN_80069BEC and the down-attack mod (plan 0079).
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

// A swung weapon of kinds 1-3 (tick FUN_8006AE28) flies out at the pitch +0x6A this start sets from its aim +0x46
// (Tomba's G+0x14A: 1 the side, 2 no side held, 4 up, 8 down): level, diagonal up or up; retail drops the down
// bit. Under ModSettings::downAttacks, in the air, down without up aims it straight down or, with a side held,
// diagonally down; on the ground it stays level.
class WeaponSwing {
public:
  // FUN_80069BEC (a0 the weapon, a1 0 to set its model).
  static void start(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

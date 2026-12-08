// game/player/weapon_swing.h — the aimed weapons' swing starts and the down-attack mod (plan 0079).
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

// An aimed weapon flies out at the pitch +0x6A its start sets from its aim +0x46 (Tomba's G+0x14A: 1 the side,
// 2 no side held, 4 up, 8 down): level, diagonal up or up; retail drops the down bit. Under
// ModSettings::downAttacks, in the air, down without up aims it straight down or, with a side held, diagonally
// down; on the ground it stays level. Kinds 7-9 (FUN_8006C478) take no aim and are not here.
class WeaponSwing {
public:
  // FUN_80069BEC, the blackjack family (kinds 1-3, tick FUN_8006AE28): a0 the weapon, a1 0 to set its model.
  static void blackjack(Core *core);
  // FUN_8006B124, the boomerang family (kinds 4-6, tick FUN_8006BB6C): a0 the weapon, a1 0 to set its model.
  static void boomerang(Core *core);
  // FUN_8006923C, kind 11 (tick FUN_80069300): a0 the weapon.
  static void kind11(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

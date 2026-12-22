// mod_settings.h — Tomba! 2's optional gameplay mods: saved settings, each off by default.
#pragma once

#include "draw_distance.h"
#include "title_settings.h"

#include <cstdint>
#include <span>

namespace tomba {

// One owned-suit effect each; its setting lends that effect while the suit is in the inventory and not worn.
enum class SuitEffect : std::uint8_t {
  BirdFlutter,
  BirdAirControl,
  SquirrelGlide,
  SquirrelAirControl,
  SquirrelColdImmunity,
  PigJump,
  PigStomp,
  SwimmingPigSwim,
  SwimmingPigJump,
  SwimmingPigStomp,
  FlameRobeColdImmunity,
  SnowGrip,
  FreezeGuard,
  SquirrelUpdraft,
  FlameRobeFreezeImmunity,
};

// The settings menu's mod rows. Each read goes through psx::config::enh_int, so a comparison run sees every mod off.
class ModSettings {
public:
  static constexpr long kDrawDistanceDefaultPercent = 100;
  static constexpr long kBossHitPointsDefault = 6;
  static constexpr long kBossHitPointsMax = 8; // the vitality gauge's eight segments

  // PSXPORT_TOMBA2_DRAW_DISTANCE: how much farther than retail an object in view is kept.
  static psx::game::DrawDistance drawDistance();
  // PSXPORT_TOMBA2_PIT_VOID_OUT: a fall onto a death floor voids out as a water fall does.
  static bool pitVoidOut();
  // PSXPORT_TOMBA2_QUICK_SAND_PIT: one barrow load fills the sorting room's pit (plan 0165).
  static bool quickSandPit();
  // PSXPORT_TOMBA2_SEA_AND_SKY: the backdrop's sea is the game's water to the horizon under a sky with 3D clouds.
  static bool seaAndSky();
  // PSXPORT_TOMBA2_BETTER_WATER: the game's water surfaces drawn finer, swelling and lit (plan 0075).
  static bool betterWater();
  // PSXPORT_TOMBA2_BETTER_FIRE: the game's flames cross-faded between their frames, with embers (plan 0077).
  static bool betterFire();
  // PSXPORT_TOMBA2_SEA_SWIM: Tomba can swim out into that sea (plan 0068); it brings the sea with it.
  static bool seaSwim();
  // PSXPORT_TOMBA2_VECTOR_HUD: the vitality gauge drawn as shapes and lettering at the output's resolution.
  static bool vectorHud();
  // PSXPORT_TOMBA2_SUN_SHADOWS: under the real sky, the field casts shadows from its sun (plan 0069).
  static bool sunShadows();
  // PSXPORT_TOMBA2_SOLID_OBJECTS: gems, fences, ladders and bridge ropes drawn as solids in place of their flat art
  // (plan 0071).
  static bool solidObjects();
  // PSXPORT_TOMBA2_CHARLES_COOP: a second controller plays Charles alongside Tomba (plan 0064).
  static bool charlesCoop();
  // PSXPORT_TOMBA2_BOSS_FIGHTS: an Evil Pig is worn down by hits, stunned, then grabbed and thrown without aiming.
  static bool bossFights();
  // PSXPORT_TOMBA2_BOSS_HIT_POINTS: the hits each round of a boss fight takes.
  static int bossHitPoints();
  // PSXPORT_TOMBA2_DOWN_ATTACKS: down (or down and a side) with the attack swings the blackjack below Tomba.
  static bool downAttacks();
  // PSXPORT_TOMBA2_SUIT_*: an owned suit lends this effect, worn or not.
  static bool suitEffect(SuitEffect effect);

  static std::span<const psx::game::TitleIntSetting> titleIntSettings();
  // The rows of the game's Options -> Extras page (plan 0078): better water, better fire, sea swim, pits, co-op.
  static std::span<const psx::game::TitleIntSetting> extras();
  // The settings row of the effects an owned item lends, empty for an item that lends none.
  static std::span<const psx::game::TitleIntSetting> suitEffects(std::uint8_t item);
  // The row every heavier suit shares (snow grip, freeze guard), empty for an item that is not one.
  static std::span<const psx::game::TitleIntSetting> heavierSuitEffects(std::uint8_t item);
};

} // namespace tomba

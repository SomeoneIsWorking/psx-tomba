// mod_settings.h — Tomba! 2's saved settings: the optional mods, each off by default, and the game's own options.
#pragma once

#include "draw_distance.h"
#include "title_settings.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tomba {

// What a suit can change about how Tomba acts. Each has one setting: 0 leaves it to the worn suit, as retail plays; a
// higher choice takes it from a suit he owns, whatever he wears.
enum class SuitAction : std::uint8_t { Jump, Stomp, Swim, Cold, Snow, Speak };

inline constexpr long kAsWorn = 0;
inline constexpr long kJumpPig = 1; // the three jumps exclude each other
inline constexpr long kJumpFlutter = 2;
inline constexpr long kJumpGlide = 3;
inline constexpr long kJumpNone = 4;
inline constexpr long kAlways = 1;
inline constexpr long kNone = 2;

// The choice of `action` that takes the ability away, even from the suit he wears.
constexpr long noneOf(SuitAction action) {
  return action == SuitAction::Jump ? kJumpNone : kNone;
}

// One choice of an action's setting and the suits that lend it.
struct SuitPower {
  SuitAction action;
  long choice;
  const char *label; // the Items tab's word for it
  std::span<const std::uint8_t> suits;

  [[nodiscard]] bool lentBy(std::uint8_t item) const;
  [[nodiscard]] bool on() const;
  void toggle() const; // between this choice and the worn suit's
};

// The game's own options, which its Options pages held: message speed 0..2, voices off, mono, and music and effects
// volume 0..9. GameOptions (ui/game_options.h) gives them to the game.
enum class GameOption : std::uint8_t { MessageSpeed, VoicesOff, Mono, MusicVolume, EffectsVolume };
inline constexpr std::size_t kGameOptions = 5;

// The settings menu's mod rows. Each read goes through psx::config::enh_int, so a comparison run sees every mod off.
class ModSettings {
public:
  // Draw distance "Far", the default: twice the game's own.
  static constexpr long kFarPercent = 100;
  static constexpr long kBossHitPointsDefault = 6;
  static constexpr long kBossHitPointsMax = 8; // the vitality gauge's eight segments

  // PSXPORT_TOMBA2_VIEW_DISTANCE: how much farther than retail an object in view is kept.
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
  // PSXPORT_TOMBA2_BETTER_LAVA: A01's lava drawn from noise in its pictures' likeness (plan 0183).
  static bool betterLava();
  // 1 soft, 2 strong: two looks to choose from (plan 0183), as psx::present::LavaShade::strength.
  static float betterLavaStrength();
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
  // PSXPORT_TOMBA2_JUMP, _STOMP, _SWIM, _COLD, _SNOW, _SPEAK: the player's choice for a suit's action (plan 0063).
  static long suitAction(SuitAction action);
  static std::span<const SuitPower> suitPowers();
  // PSXPORT_TOMBA2_MESSAGE_SPEED, _VOICES_OFF, _MONO, _MUSIC_VOLUME, _EFFECTS_VOLUME.
  static std::uint8_t gameOption(GameOption option);
  // The action `setting` chooses for, or none.
  static std::optional<SuitAction> actionOf(const psx::game::TitleIntSetting &setting);

  static std::span<const psx::game::TitleIntSetting> titleIntSettings();
};

} // namespace tomba

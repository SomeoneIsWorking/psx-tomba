#include "entry/mod_settings.h"

#include "config_var.h"
#include "draw_distance.h"
#include "enhancement_gate.h"
#include "items/suit_items.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace tomba {
namespace {

psx::config::Var<long>
    cvDrawDistance("PSXPORT_TOMBA2_DRAW_DISTANCE", ModSettings::kDrawDistanceDefaultPercent, psx::config::kSaved);
psx::config::Var<long> cvPitVoidOut("PSXPORT_TOMBA2_PIT_VOID_OUT", 0, psx::config::kSaved);
psx::config::Var<long> cvQuickSandPit("PSXPORT_TOMBA2_QUICK_SAND_PIT", 0, psx::config::kSaved);
psx::config::Var<long> cvSeaAndSky("PSXPORT_TOMBA2_SEA_AND_SKY", 0, psx::config::kSaved);
psx::config::Var<long> cvVectorHud("PSXPORT_TOMBA2_VECTOR_HUD", 0, psx::config::kSaved);
psx::config::Var<long> cvSunShadows("PSXPORT_TOMBA2_SUN_SHADOWS", 0, psx::config::kSaved);
psx::config::Var<long> cvSolidObjects("PSXPORT_TOMBA2_SOLID_OBJECTS", 0, psx::config::kSaved);
psx::config::Var<long> cvBetterWater("PSXPORT_TOMBA2_BETTER_WATER", 0, psx::config::kSaved);
psx::config::Var<long> cvBetterFire("PSXPORT_TOMBA2_BETTER_FIRE", 0, psx::config::kSaved);
psx::config::Var<long> cvSeaSwim("PSXPORT_TOMBA2_SEA_SWIM", 0, psx::config::kSaved);
psx::config::Var<long> cvCharlesCoop("PSXPORT_TOMBA2_CHARLES_COOP", 0, psx::config::kSaved);
psx::config::Var<long> cvBossFights("PSXPORT_TOMBA2_BOSS_FIGHTS", 0, psx::config::kSaved);
psx::config::Var<long>
    cvBossHitPoints("PSXPORT_TOMBA2_BOSS_HIT_POINTS", ModSettings::kBossHitPointsDefault, psx::config::kSaved);
psx::config::Var<long> cvDownAttacks("PSXPORT_TOMBA2_DOWN_ATTACKS", 0, psx::config::kSaved);
psx::config::Var<long> cvBirdFlutter("PSXPORT_TOMBA2_SUIT_BIRD_FLUTTER", 0, psx::config::kSaved);
psx::config::Var<long> cvBirdAirControl("PSXPORT_TOMBA2_SUIT_BIRD_AIR_CONTROL", 0, psx::config::kSaved);
psx::config::Var<long> cvSquirrelGlide("PSXPORT_TOMBA2_SUIT_SQUIRREL_GLIDE", 0, psx::config::kSaved);
psx::config::Var<long> cvSquirrelAirControl("PSXPORT_TOMBA2_SUIT_SQUIRREL_AIR_CONTROL", 0, psx::config::kSaved);
psx::config::Var<long> cvSquirrelCold("PSXPORT_TOMBA2_SUIT_SQUIRREL_COLD", 0, psx::config::kSaved);
psx::config::Var<long> cvPigJump("PSXPORT_TOMBA2_SUIT_PIG_JUMP", 0, psx::config::kSaved);
psx::config::Var<long> cvPigStomp("PSXPORT_TOMBA2_SUIT_PIG_STOMP", 0, psx::config::kSaved);
psx::config::Var<long> cvSwimmingPigSwim("PSXPORT_TOMBA2_SUIT_SWIMMING_PIG_SWIM", 0, psx::config::kSaved);
psx::config::Var<long> cvSwimmingPigJump("PSXPORT_TOMBA2_SUIT_SWIMMING_PIG_JUMP", 0, psx::config::kSaved);
psx::config::Var<long> cvSwimmingPigStomp("PSXPORT_TOMBA2_SUIT_SWIMMING_PIG_STOMP", 0, psx::config::kSaved);
psx::config::Var<long> cvFlameRobeCold("PSXPORT_TOMBA2_SUIT_FLAME_ROBE_COLD", 0, psx::config::kSaved);
psx::config::Var<long> cvSnowGrip("PSXPORT_TOMBA2_SUIT_SNOW_GRIP", 0, psx::config::kSaved);
psx::config::Var<long> cvFreezeGuard("PSXPORT_TOMBA2_SUIT_FREEZE_GUARD", 0, psx::config::kSaved);
psx::config::Var<long> cvSquirrelUpdraft("PSXPORT_TOMBA2_SUIT_SQUIRREL_UPDRAFT", 0, psx::config::kSaved);
psx::config::Var<long> cvFlameRobeFreeze("PSXPORT_TOMBA2_SUIT_FLAME_ROBE_FREEZE", 0, psx::config::kSaved);
const psx::config::Registration kRegistration{
    cvDrawDistance, cvPitVoidOut,  cvSeaAndSky,       cvVectorHud,       cvSunShadows,         cvSolidObjects,
    cvSeaSwim,      cvBirdFlutter, cvBirdAirControl,  cvSquirrelGlide,   cvSquirrelAirControl, cvSquirrelCold,
    cvPigJump,      cvPigStomp,    cvSwimmingPigSwim, cvSwimmingPigJump, cvSwimmingPigStomp,   cvFlameRobeCold,
    cvSnowGrip,     cvFreezeGuard, cvSquirrelUpdraft, cvFlameRobeFreeze, cvBetterWater,        cvBetterFire,
    cvCharlesCoop,  cvBossFights,  cvBossHitPoints,   cvDownAttacks,     cvQuickSandPit};

// In SuitEffect order.
const std::array<psx::config::Var<long> *, 15> kSuitEffects{
    &cvBirdFlutter,
    &cvBirdAirControl,
    &cvSquirrelGlide,
    &cvSquirrelAirControl,
    &cvSquirrelCold,
    &cvPigJump,
    &cvPigStomp,
    &cvSwimmingPigSwim,
    &cvSwimmingPigJump,
    &cvSwimmingPigStomp,
    &cvFlameRobeCold,
    &cvSnowGrip,
    &cvFreezeGuard,
    &cvSquirrelUpdraft,
    &cvFlameRobeFreeze,
};

const std::array<const char *, 2> kOffOn{"Off", "On"};
constexpr std::size_t kExtras = 8;
constexpr psx::config::SteppedRange kBossHitPointsRange{.min = 1, .max = ModSettings::kBossHitPointsMax, .step = 1};
constexpr const char *kBirdRow = "Bird Clothes";
constexpr const char *kSquirrelRow = "Squirrel Clothes";
constexpr const char *kPigRow = "Pig Suit";
constexpr const char *kSwimmingPigRow = "Swimming Pig Suit";
constexpr const char *kFlameRobeRow = "Evil Flame Pig Robe";
constexpr const char *kHeavierRow = "Any heavier suit";
// One row per suit, each effect a part of it; an owned suit lends the effects that are on.
// The game's Options -> Extras rows lead (kExtras); all but co-op leave the overlay for them.
const std::array<psx::game::TitleIntSetting, 29> kTitleIntSettings{{
    {.id = "better_water",
     .label = "Better water",
     .unit = "",
     .var = &cvBetterWater,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .gameMenu = true},
    {.id = "better_fire",
     .label = "Better fire",
     .unit = "",
     .var = &cvBetterFire,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .gameMenu = true},
    {.id = "sea_swim",
     .label = "Open sea swim",
     .unit = "",
     .var = &cvSeaSwim,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .gameMenu = true},
    {.id = "pit_void_out",
     .label = "Pits void out",
     .unit = "",
     .var = &cvPitVoidOut,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .gameMenu = true},
    {.id = "charles_coop",
     .label = "Co-op Charles",
     .unit = "",
     .var = &cvCharlesCoop,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn},
    {.id = "boss_fights",
     .label = "Boss fights",
     .unit = "",
     .var = &cvBossFights,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .gameMenu = true},
    {.id = "boss_hit_points",
     .label = "Boss hit points",
     .unit = "",
     .var = &cvBossHitPoints,
     .range = kBossHitPointsRange,
     .gameMenu = true},
    {.id = "down_attacks",
     .label = "Down attacks",
     .unit = "",
     .var = &cvDownAttacks,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .gameMenu = true},
    {.id = "draw_distance",
     .label = "Draw Distance",
     .unit = "%",
     .var = &cvDrawDistance,
     .range = psx::game::kDrawDistanceRange},
    {.id = "sea_and_sky",
     .label = "Real sea and sky",
     .unit = "",
     .var = &cvSeaAndSky,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn},
    {.id = "vector_hud",
     .label = "Vector HP display",
     .unit = "",
     .var = &cvVectorHud,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn},
    {.id = "sun_shadows",
     .label = "Sun shadows",
     .unit = "",
     .var = &cvSunShadows,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn},
    {.id = "solid_objects",
     .label = "3D objects",
     .unit = "",
     .var = &cvSolidObjects,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn},
    {.id = "quick_sand_pit",
     .label = "Sand pit fills in one trip",
     .unit = "",
     .var = &cvQuickSandPit,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn},
    {.id = "suit_bird_flutter",
     .label = "Flutter",
     .unit = "",
     .var = &cvBirdFlutter,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kBirdRow},
    {.id = "suit_bird_air_control",
     .label = "Air control",
     .unit = "",
     .var = &cvBirdAirControl,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kBirdRow},
    {.id = "suit_squirrel_glide",
     .label = "Glide",
     .unit = "",
     .var = &cvSquirrelGlide,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kSquirrelRow},
    {.id = "suit_squirrel_air_control",
     .label = "Air control",
     .unit = "",
     .var = &cvSquirrelAirControl,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kSquirrelRow},
    {.id = "suit_squirrel_cold",
     .label = "Cold immunity",
     .unit = "",
     .var = &cvSquirrelCold,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kSquirrelRow},
    {.id = "suit_squirrel_updraft",
     .label = "Updraft",
     .unit = "",
     .var = &cvSquirrelUpdraft,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kSquirrelRow},
    {.id = "suit_pig_jump",
     .label = "Jump",
     .unit = "",
     .var = &cvPigJump,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kPigRow},
    {.id = "suit_pig_stomp",
     .label = "Stomp",
     .unit = "",
     .var = &cvPigStomp,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kPigRow},
    {.id = "suit_swimming_pig_swim",
     .label = "Swim",
     .unit = "",
     .var = &cvSwimmingPigSwim,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kSwimmingPigRow},
    {.id = "suit_swimming_pig_jump",
     .label = "Jump",
     .unit = "",
     .var = &cvSwimmingPigJump,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kSwimmingPigRow},
    {.id = "suit_swimming_pig_stomp",
     .label = "Stomp",
     .unit = "",
     .var = &cvSwimmingPigStomp,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kSwimmingPigRow},
    {.id = "suit_flame_robe_cold",
     .label = "Cold immunity",
     .unit = "",
     .var = &cvFlameRobeCold,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kFlameRobeRow},
    {.id = "suit_flame_robe_freeze",
     .label = "Freeze immunity",
     .unit = "",
     .var = &cvFlameRobeFreeze,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kFlameRobeRow},
    {.id = "suit_snow_grip",
     .label = "Snow grip",
     .unit = "",
     .var = &cvSnowGrip,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kHeavierRow},
    {.id = "suit_freeze_guard",
     .label = "Freeze guard",
     .unit = "",
     .var = &cvFreezeGuard,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .row = kHeavierRow},
}};

// The row whose effects an owned item lends.
struct ItemRow {
  std::uint8_t item;
  const char *row;
};
constexpr std::array<ItemRow, 5> kItemRows{{
    {suit_items::kBird, kBirdRow},
    {suit_items::kSquirrel, kSquirrelRow},
    {suit_items::kPig, kPigRow},
    {suit_items::kSwimmingPig, kSwimmingPigRow},
    {suit_items::kFlameRobe, kFlameRobeRow},
}};

std::span<const psx::game::TitleIntSetting> rowNamed(std::string_view row) {
  for (std::size_t i = 0; i < kTitleIntSettings.size(); ++i) {
    if (kTitleIntSettings[i].row != nullptr && row == kTitleIntSettings[i].row) {
      return psx::game::titleSettingRowAt(kTitleIntSettings, i).parts;
    }
  }
  return {};
}

} // namespace

psx::game::DrawDistance ModSettings::drawDistance() {
  return psx::game::DrawDistance(psx::config::enh_int(cvDrawDistance));
}

bool ModSettings::pitVoidOut() {
  return psx::config::enh_int(cvPitVoidOut) != 0;
}

bool ModSettings::quickSandPit() {
  return psx::config::enh_int(cvQuickSandPit) != 0;
}

bool ModSettings::seaAndSky() {
  return psx::config::enh_int(cvSeaAndSky) != 0 || seaSwim();
}

bool ModSettings::betterWater() {
  return psx::config::enh_int(cvBetterWater) != 0;
}

bool ModSettings::betterFire() {
  return psx::config::enh_int(cvBetterFire) != 0;
}

bool ModSettings::seaSwim() {
  return psx::config::enh_int(cvSeaSwim) != 0;
}

bool ModSettings::vectorHud() {
  return psx::config::enh_int(cvVectorHud) != 0;
}

bool ModSettings::sunShadows() {
  return psx::config::enh_int(cvSunShadows) != 0;
}

bool ModSettings::solidObjects() {
  return psx::config::enh_int(cvSolidObjects) != 0;
}

bool ModSettings::charlesCoop() {
  return psx::config::enh_int(cvCharlesCoop) != 0;
}

bool ModSettings::bossFights() {
  return psx::config::enh_int(cvBossFights) != 0;
}

bool ModSettings::downAttacks() {
  return psx::config::enh_int(cvDownAttacks) != 0;
}

int ModSettings::bossHitPoints() {
  return static_cast<int>(kBossHitPointsRange.clamp(cvBossHitPoints.get()));
}

bool ModSettings::suitEffect(SuitEffect effect) {
  return psx::config::enh_int(*kSuitEffects[static_cast<std::size_t>(effect)]) != 0;
}

std::span<const psx::game::TitleIntSetting> ModSettings::titleIntSettings() {
  return kTitleIntSettings;
}

std::span<const psx::game::TitleIntSetting> ModSettings::extras() {
  return std::span<const psx::game::TitleIntSetting>(kTitleIntSettings).first(kExtras);
}

std::span<const psx::game::TitleIntSetting> ModSettings::suitEffects(std::uint8_t item) {
  for (const ItemRow &entry : kItemRows) {
    if (entry.item == item) {
      return rowNamed(entry.row);
    }
  }
  return {};
}

std::span<const psx::game::TitleIntSetting> ModSettings::heavierSuitEffects(std::uint8_t item) {
  return suit_items::heavier(item) ? rowNamed(kHeavierRow) : std::span<const psx::game::TitleIntSetting>();
}

} // namespace tomba

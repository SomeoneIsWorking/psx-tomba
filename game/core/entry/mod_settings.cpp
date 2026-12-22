#include "entry/mod_settings.h"

#include "config_var.h"
#include "draw_distance.h"
#include "enhancement_gate.h"
#include "items/suit_items.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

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
psx::config::Var<long> cvJump("PSXPORT_TOMBA2_JUMP", kAsWorn, psx::config::kSaved);
psx::config::Var<long> cvStomp("PSXPORT_TOMBA2_STOMP", kAsWorn, psx::config::kSaved);
psx::config::Var<long> cvSwim("PSXPORT_TOMBA2_SWIM", kAsWorn, psx::config::kSaved);
psx::config::Var<long> cvCold("PSXPORT_TOMBA2_COLD", kAsWorn, psx::config::kSaved);
psx::config::Var<long> cvSnow("PSXPORT_TOMBA2_SNOW", kAsWorn, psx::config::kSaved);
const psx::config::Registration kRegistration{cvDrawDistance,
                                              cvPitVoidOut,
                                              cvSeaAndSky,
                                              cvVectorHud,
                                              cvSunShadows,
                                              cvSolidObjects,
                                              cvSeaSwim,
                                              cvBetterWater,
                                              cvBetterFire,
                                              cvCharlesCoop,
                                              cvBossFights,
                                              cvBossHitPoints,
                                              cvDownAttacks,
                                              cvQuickSandPit,
                                              cvJump,
                                              cvStomp,
                                              cvSwim,
                                              cvCold,
                                              cvSnow};

// In SuitAction order.
const std::array<psx::config::Var<long> *, 5> kSuitActions{&cvJump, &cvStomp, &cvSwim, &cvCold, &cvSnow};

constexpr std::array<std::uint8_t, 1> kBirdOnly{suit_items::kBird};
constexpr std::array<std::uint8_t, 1> kSquirrelOnly{suit_items::kSquirrel};
constexpr std::array<std::uint8_t, 1> kSwimmingPigOnly{suit_items::kSwimmingPig};
constexpr std::array<std::uint8_t, 2> kPigs{suit_items::kPig, suit_items::kSwimmingPig};
constexpr std::array<std::uint8_t, 2> kWarm{suit_items::kSquirrel, suit_items::kFlameRobe};
constexpr auto kHeavier = [] {
  std::array<std::uint8_t, suit_items::kLastRobe - suit_items::kSquirrel + 1> items{};
  for (std::size_t i = 0; i < items.size(); ++i) {
    items.at(i) = static_cast<std::uint8_t>(suit_items::kSquirrel + i);
  }
  return items;
}();
constexpr std::array<SuitPower, 7> kSuitPowers{{
    {SuitAction::Jump, kJumpPig, "Jump", kPigs},
    {SuitAction::Jump, kJumpFlutter, "Flutter", kBirdOnly},
    {SuitAction::Jump, kJumpGlide, "Glide", kSquirrelOnly},
    {SuitAction::Stomp, kAlways, "Stomp", kPigs},
    {SuitAction::Swim, kAlways, "Swim", kSwimmingPigOnly},
    {SuitAction::Cold, kAlways, "Cold", kWarm},
    {SuitAction::Snow, kAlways, "Snow", kHeavier},
}};

const std::array<const char *, 4> kJumps{"As worn", "Pig jump", "Bird flutter", "Squirrel glide"};
const std::array<const char *, 2> kWornAlways{"As worn", "Always"};
const std::array<const char *, 2> kOffOn{"Off", "On"};
constexpr std::size_t kExtras = 8;
constexpr psx::config::SteppedRange kBossHitPointsRange{.min = 1, .max = ModSettings::kBossHitPointsMax, .step = 1};
// The game's Options -> Extras rows lead (kExtras); all but co-op leave the overlay for them.
const std::array<psx::game::TitleIntSetting, 19> kTitleIntSettings{{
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
    {.id = "jump",
     .label = "Jump",
     .unit = "",
     .var = &cvJump,
     .range = {.min = 0, .max = 3, .step = 1},
     .labels = kJumps},
    {.id = "stomp",
     .label = "Stomp",
     .unit = "",
     .var = &cvStomp,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kWornAlways},
    {.id = "swim",
     .label = "Swim",
     .unit = "",
     .var = &cvSwim,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kWornAlways},
    {.id = "cold",
     .label = "Cold",
     .unit = "",
     .var = &cvCold,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kWornAlways},
    {.id = "snow",
     .label = "Snow",
     .unit = "",
     .var = &cvSnow,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kWornAlways},
}};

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

long ModSettings::suitAction(SuitAction action) {
  return psx::config::enh_int(*kSuitActions[static_cast<std::size_t>(action)]);
}

std::span<const SuitPower> ModSettings::suitPowers() {
  return kSuitPowers;
}

std::optional<SuitAction> ModSettings::actionOf(const psx::game::TitleIntSetting &setting) {
  const auto found = std::ranges::find(kSuitActions, setting.var);
  if (found == kSuitActions.end()) {
    return std::nullopt;
  }
  return static_cast<SuitAction>(found - kSuitActions.begin());
}

bool SuitPower::lentBy(std::uint8_t item) const {
  return std::ranges::find(suits, item) != suits.end();
}

bool SuitPower::on() const {
  return kSuitActions[static_cast<std::size_t>(action)]->get() == choice;
}

void SuitPower::toggle() const {
  kSuitActions[static_cast<std::size_t>(action)]->set(on() ? kAsWorn : choice, psx::config::Layer::Value);
}

std::span<const psx::game::TitleIntSetting> ModSettings::titleIntSettings() {
  return kTitleIntSettings;
}

std::span<const psx::game::TitleIntSetting> ModSettings::extras() {
  return std::span<const psx::game::TitleIntSetting>(kTitleIntSettings).first(kExtras);
}

} // namespace tomba

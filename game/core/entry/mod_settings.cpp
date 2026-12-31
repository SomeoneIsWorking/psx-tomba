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

// Which of kDrawDistances; its first name, _DRAW_DISTANCE, held a percentage.
psx::config::Var<long> cvDrawDistance("PSXPORT_TOMBA2_VIEW_DISTANCE", 1, psx::config::kSaved);
psx::config::Var<long> cvPitVoidOut("PSXPORT_TOMBA2_PIT_VOID_OUT", 0, psx::config::kSaved);
psx::config::Var<long> cvQuickSandPit("PSXPORT_TOMBA2_QUICK_SAND_PIT", 0, psx::config::kSaved);
psx::config::Var<long> cvSeaAndSky("PSXPORT_TOMBA2_SEA_AND_SKY", 0, psx::config::kSaved);
psx::config::Var<long> cvVectorHud("PSXPORT_TOMBA2_VECTOR_HUD", 0, psx::config::kSaved);
psx::config::Var<long> cvSunShadows("PSXPORT_TOMBA2_SUN_SHADOWS", 0, psx::config::kSaved);
psx::config::Var<long> cvSolidObjects("PSXPORT_TOMBA2_SOLID_OBJECTS", 0, psx::config::kSaved);
psx::config::Var<long> cvBetterWater("PSXPORT_TOMBA2_BETTER_WATER", 0, psx::config::kSaved);
psx::config::Var<long> cvBetterFire("PSXPORT_TOMBA2_BETTER_FIRE", 0, psx::config::kSaved);
psx::config::Var<long> cvBetterLava("PSXPORT_TOMBA2_BETTER_LAVA", 0, psx::config::kSaved);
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
psx::config::Var<long> cvSpeak("PSXPORT_TOMBA2_SPEAK", kAsWorn, psx::config::kSaved);
// Retail's own defaults (FUN_8007B328).
psx::config::Var<long> cvMessageSpeed("PSXPORT_TOMBA2_MESSAGE_SPEED", 1, psx::config::kSaved);
psx::config::Var<long> cvVoicesOff("PSXPORT_TOMBA2_VOICES_OFF", 0, psx::config::kSaved);
psx::config::Var<long> cvMono("PSXPORT_TOMBA2_MONO", 0, psx::config::kSaved);
psx::config::Var<long> cvMusicVolume("PSXPORT_TOMBA2_MUSIC_VOLUME", 7, psx::config::kSaved);
psx::config::Var<long> cvEffectsVolume("PSXPORT_TOMBA2_EFFECTS_VOLUME", 9, psx::config::kSaved);
const psx::config::Registration kRegistration{
    cvDrawDistance, cvPitVoidOut, cvSeaAndSky,  cvVectorHud,   cvSunShadows,   cvSolidObjects,  cvSeaSwim,
    cvBetterWater,  cvBetterFire, cvBetterLava, cvCharlesCoop, cvBossFights,   cvBossHitPoints, cvDownAttacks,
    cvQuickSandPit, cvJump,       cvStomp,      cvSwim,        cvCold,         cvSnow,          cvSpeak,
    cvMessageSpeed, cvVoicesOff,  cvMono,       cvMusicVolume, cvEffectsVolume};

// In SuitAction order.
const std::array<psx::config::Var<long> *, 6> kSuitActions{&cvJump, &cvStomp, &cvSwim, &cvCold, &cvSnow, &cvSpeak};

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
constexpr std::array<SuitPower, 8> kSuitPowers{{
    {SuitAction::Jump, kJumpPig, "Jump", kPigs},
    {SuitAction::Jump, kJumpFlutter, "Flutter", kBirdOnly},
    {SuitAction::Jump, kJumpGlide, "Glide", kSquirrelOnly},
    {SuitAction::Stomp, kAlways, "Stomp", kPigs},
    {SuitAction::Swim, kAlways, "Swim", kSwimmingPigOnly},
    {SuitAction::Cold, kAlways, "Cold", kWarm},
    {SuitAction::Snow, kAlways, "Snow", kHeavier},
    {SuitAction::Speak, kAlways, "Speak", kPigs},
}};

const std::array<const char *, 5> kJumps{"As worn", "Pig jump", "Bird flutter", "Squirrel glide", "None"};
const std::array<const char *, 3> kWornAlways{"As worn", "Always", "None"};
const std::array<const char *, 3> kLanguages{"As worn", "Pig", "None"};
const std::array<const char *, 2> kOffOn{"Off", "On"};
// The original distance, twice it, and four times it, past where the longest view ends (docs/project-state.md, Draw
// distance).
const std::array<const char *, 3> kDrawDistances{"Vanilla", "Far", "Farthest"};
constexpr std::array<long, 3> kDrawDistancePercent{0, ModSettings::kFarPercent, 300};
constexpr psx::config::SteppedRange kDrawDistancePlaces{.min = 0, .max = 2, .step = 1};
const std::array<const char *, 2> kOnOff{"On", "Off"}; // retail's order for Voices
const std::array<const char *, 3> kSpeeds{"Slow", "Normal", "Fast"};
const std::array<const char *, 3> kLavaLooks{"Off", "Soft", "Strong"};
const std::array<const char *, 2> kSpeakers{"Stereo", "Mono"};
constexpr long kVolumeMax = 9;
constexpr psx::config::SteppedRange kBossHitPointsRange{.min = 1, .max = ModSettings::kBossHitPointsMax, .step = 1};
// The last five are the game's own options, in GameOption's order.
constexpr std::size_t kFirstGameOption = 21;
const std::array<psx::game::TitleIntSetting, kFirstGameOption + kGameOptions> kTitleIntSettings{{
    {.id = "better_water",
     .label = "Better water",
     .unit = "",
     .var = &cvBetterWater,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetReimagined(0, 1)},
    {.id = "better_fire",
     .label = "Better fire",
     .unit = "",
     .var = &cvBetterFire,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetReimagined(0, 1)},
    {.id = "better_lava",
     .label = "Better lava",
     .unit = "",
     .var = &cvBetterLava,
     .range = {.min = 0, .max = 2, .step = 1},
     .labels = kLavaLooks,
     .preset = psx::game::presetReimagined(0, 1)},
    {.id = "sea_swim",
     .label = "Open sea swim",
     .unit = "",
     .var = &cvSeaSwim,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetChosen(0)},
    {.id = "pit_void_out",
     .label = "Pits void out",
     .unit = "",
     .var = &cvPitVoidOut,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetChosen(0)},
    {.id = "charles_coop",
     .label = "Co-op Charles",
     .unit = "",
     .var = &cvCharlesCoop,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetChosen(0)},
    {.id = "boss_fights",
     .label = "Boss fights",
     .unit = "",
     .var = &cvBossFights,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetChosen(0)},
    {.id = "boss_hit_points",
     .label = "Boss hit points",
     .unit = "",
     .var = &cvBossHitPoints,
     .range = kBossHitPointsRange,
     .preset = psx::game::presetLeftAlone()},
    {.id = "down_attacks",
     .label = "Down attacks",
     .unit = "",
     .var = &cvDownAttacks,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetChosen(0)},
    {.id = "draw_distance",
     .label = "Draw distance",
     .unit = "",
     .var = &cvDrawDistance,
     .range = kDrawDistancePlaces,
     .labels = kDrawDistances,
     .preset = psx::game::presetModern(0, 1)},
    {.id = "sea_and_sky",
     .label = "Real sea and sky",
     .unit = "",
     .var = &cvSeaAndSky,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetReimagined(0, 1)},
    {.id = "vector_hud",
     .label = "Vector HP display",
     .unit = "",
     .var = &cvVectorHud,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetReimagined(0, 1)},
    {.id = "sun_shadows",
     .label = "Sun shadows",
     .unit = "",
     .var = &cvSunShadows,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetReimagined(0, 1)},
    {.id = "solid_objects",
     .label = "3D objects",
     .unit = "",
     .var = &cvSolidObjects,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetReimagined(0, 1)},
    {.id = "quick_sand_pit",
     .label = "Sand pit fills in one trip",
     .unit = "",
     .var = &cvQuickSandPit,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOffOn,
     .preset = psx::game::presetChosen(0)},
    {.id = "jump",
     .label = "Jump",
     .unit = "",
     .var = &cvJump,
     .range = {.min = 0, .max = 4, .step = 1},
     .labels = kJumps,
     .preset = psx::game::presetChosen(kAsWorn)},
    {.id = "stomp",
     .label = "Stomp",
     .unit = "",
     .var = &cvStomp,
     .range = {.min = 0, .max = 2, .step = 1},
     .labels = kWornAlways,
     .preset = psx::game::presetChosen(kAsWorn)},
    {.id = "swim",
     .label = "Swim",
     .unit = "",
     .var = &cvSwim,
     .range = {.min = 0, .max = 2, .step = 1},
     .labels = kWornAlways,
     .preset = psx::game::presetChosen(kAsWorn)},
    {.id = "cold",
     .label = "Cold",
     .unit = "",
     .var = &cvCold,
     .range = {.min = 0, .max = 2, .step = 1},
     .labels = kWornAlways,
     .preset = psx::game::presetChosen(kAsWorn)},
    {.id = "snow",
     .label = "Snow",
     .unit = "",
     .var = &cvSnow,
     .range = {.min = 0, .max = 2, .step = 1},
     .labels = kWornAlways,
     .preset = psx::game::presetChosen(kAsWorn)},
    {.id = "speak",
     .label = "Speak",
     .unit = "",
     .var = &cvSpeak,
     .range = {.min = 0, .max = 2, .step = 1},
     .labels = kLanguages,
     .preset = psx::game::presetChosen(kAsWorn)},
    {.id = "message_speed",
     .label = "Message speed",
     .unit = "",
     .var = &cvMessageSpeed,
     .range = {.min = 0, .max = 2, .step = 1},
     .labels = kSpeeds,
     .preset = psx::game::presetLeftAlone()},
    {.id = "voices",
     .label = "Voices",
     .unit = "",
     .var = &cvVoicesOff,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kOnOff,
     .preset = psx::game::presetLeftAlone()},
    {.id = "speakers",
     .label = "Speakers",
     .unit = "",
     .var = &cvMono,
     .range = {.min = 0, .max = 1, .step = 1},
     .labels = kSpeakers,
     .preset = psx::game::presetLeftAlone()},
    {.id = "music_volume",
     .label = "Music",
     .unit = "",
     .var = &cvMusicVolume,
     .range = {.min = 0, .max = kVolumeMax, .step = 1},
     .preset = psx::game::presetLeftAlone()},
    {.id = "effects_volume",
     .label = "Sound effects",
     .unit = "",
     .var = &cvEffectsVolume,
     .range = {.min = 0, .max = kVolumeMax, .step = 1},
     .preset = psx::game::presetLeftAlone()},
}};

} // namespace

psx::game::DrawDistance ModSettings::drawDistance() {
  return psx::game::DrawDistance(kDrawDistancePercent.at(
      static_cast<std::size_t>(kDrawDistancePlaces.clamp(psx::config::enh_int(cvDrawDistance)))));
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

bool ModSettings::betterLava() {
  return psx::config::enh_int(cvBetterLava) != 0;
}

float ModSettings::betterLavaStrength() {
  return psx::config::enh_int(cvBetterLava) > 1 ? 2.0f : 1.0f;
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

std::uint8_t ModSettings::gameOption(GameOption option) {
  const psx::game::TitleIntSetting &setting = kTitleIntSettings.at(kFirstGameOption + static_cast<std::size_t>(option));
  return static_cast<std::uint8_t>(setting.range.clamp(setting.var->get()));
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

} // namespace tomba

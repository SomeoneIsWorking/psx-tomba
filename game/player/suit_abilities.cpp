#include "player/suit_abilities.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "items/inventory_layout.h"
#include "items/suit_items.h"
#include "player/actor_tomba.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace tomba {
namespace {

constexpr std::uint32_t kSuitWord = player::ActorTomba::G_ADDR + 0x17Eu;
constexpr std::uint32_t kWornItem = player::ActorTomba::G_ADDR + 0x6Fu;
constexpr std::uint16_t kLightClothes = 0x30u;

// In SuitAbility order.
constexpr std::array<std::uint16_t, 10> kMasks{
    0x20u, 0x60u, 0x40u, 0x640u, 0x180u, 0x180u, 0x100u, 0x40u, 0x400u, 0x180u};

// The choice in force for `action`: the player's while one of his suits lends it, else the worn suit's.
long chosen(Core &core, SuitAction action) {
  const long choice = ModSettings::suitAction(action);
  return choice != kAsWorn && SuitAbilities::lent(core, action, choice) ? choice : kAsWorn;
}

} // namespace

bool SuitAbilities::has(Core &core, SuitAbility ability) {
  const bool worn = (core.mem_r16(kSuitWord) & mask(ability)) != 0u;
  const auto always = [&core, worn](SuitAction action) {
    const long choice = chosen(core, action);
    return choice == kAsWorn ? worn : choice != noneOf(action);
  };
  const long jump = chosen(core, SuitAction::Jump);
  switch (ability) {
  case SuitAbility::PigJump:
    return jump == kAsWorn ? worn : jump == kJumpPig;
  case SuitAbility::Flutter:
    return jump == kAsWorn ? worn : jump == kJumpFlutter;
  case SuitAbility::Glide:
  case SuitAbility::Updraft:
    return jump == kAsWorn ? worn : jump == kJumpGlide;
  case SuitAbility::AirControl: // both winged jumps steer
    return jump == kAsWorn ? worn : jump == kJumpFlutter || jump == kJumpGlide;
  case SuitAbility::Stomp:
    return always(SuitAction::Stomp);
  case SuitAbility::Swim:
    return always(SuitAction::Swim);
  case SuitAbility::Speak:
    return always(SuitAction::Speak);
  case SuitAbility::ColdImmunity:
    return always(SuitAction::Cold);
  case SuitAbility::FreezeImmunity: // the Evil Flame Pig Robe's alone
    return always(SuitAction::Cold) && (worn || owned(core, suit_items::kFlameRobe));
  }
  return worn;
}

bool SuitAbilities::lightlyDressed(Core &core) {
  const long snow = chosen(core, SuitAction::Snow);
  return snow == kAsWorn ? (core.mem_r16(kSuitWord) & kLightClothes) != 0u : snow == kNone;
}

bool SuitAbilities::owned(Core &core, std::uint8_t item) {
  return core.mem_r8(inventory_layout::kCounts + item) != 0u || core.mem_r8(kWornItem) == item;
}

bool SuitAbilities::lent(Core &core, SuitAction action, long choice) {
  return std::ranges::any_of(ModSettings::suitPowers(), [&](const SuitPower &power) {
    return power.action == action && (power.choice == choice || choice == noneOf(action)) &&
           std::ranges::any_of(power.suits, [&core](std::uint8_t item) {
             return owned(core, item);
           });
  });
}

std::uint16_t SuitAbilities::mask(SuitAbility ability) {
  return kMasks.at(static_cast<std::size_t>(ability));
}

} // namespace tomba

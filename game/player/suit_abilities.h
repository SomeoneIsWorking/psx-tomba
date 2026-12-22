// game/player/suit_abilities.h — the ability gates on Tomba's suit word G+0x17E and the owned-suit effect settings.
#pragma once

#include "entry/mod_settings.h"

#include <cstdint>

class Core;

namespace tomba {

// Tomba_suitWord (0x80067EF4) derives G+0x17E from the worn item G+0x6F: its suit index in the low nibble and one
// bit per suit (0x10 none, 0x20 Bird, 0x40 Squirrel, 0x80 Pig, 0x100 Swimming Pig, 0x400.. the robes). Each guest gate
// tests a mask of those bits; an ability names that gate. The player's choice for its action (ModSettings::suitAction)
// decides it while a suit that lends that choice is his, else the worn suit does, as in retail. The word is never
// written.
enum class SuitAbility : std::uint8_t {
  Flutter,        // 0x20: the Bird's fall flutter
  AirControl,     // 0x60: the winged rise and air steer (Bird, Squirrel)
  Glide,          // 0x40: the Squirrel's glide
  ColdImmunity,   // 0x640: the cold idle skipped (Squirrel, Clear Fruit, Evil Flame Pig Robe)
  PigJump,        // 0x180: the Pig suits' launch, rise and release brake
  Stomp,          // 0x180: the Pig suits' air stomp
  Swim,           // 0x100: the Swimming Pig Suit's swim
  Updraft,        // 0x40: the Squirrel's longer reach into updrafts
  FreezeImmunity, // 0x400: A0B's updraft never freezes the Evil Flame Pig Robe
  Speak,          // 0x180: the Circus Village's pigs understand the Pig suits
};

class SuitAbilities {
public:
  static bool has(Core &core, SuitAbility ability);
  // The light-clothes handicaps (0x30: no suit or the Bird): the snow slip and area 4's freezing touch. As worn, unless
  // a heavier suit is his and Snow is chosen: Always lifts them, None keeps them in any suit.
  static bool lightlyDressed(Core &core);
  // Whether the suit is his: in the inventory, or worn.
  static bool owned(Core &core, std::uint8_t item);
  // Whether a suit that lends `choice` of `action` is his; for None, any suit that lends the action.
  static bool lent(Core &core, SuitAction action, long choice);
  // The guest mask a gate tests, for its log line.
  static std::uint16_t mask(SuitAbility ability);
};

} // namespace tomba

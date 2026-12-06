#pragma once
#include <cstdint>

class Core;

// The community debug menu's GRANT ALL ITEMS: its items up to 1 for the unique ones and 9 for the consumables,
// each given through the game's own give (0x8004D4F4) so the Items tab's per-kind places and counters follow.
namespace tomba {

class ItemGrant {
public:
  static void all(Core &core);
};

} // namespace tomba

// game/ui/game_options.h — the game's own options, set in the port's menu (plan 0078).
#pragma once

class Core;

namespace tomba {

// The player's settings are the owner: the game's option block follows them, whatever a new game or a loaded save put
// there. Retail's Options pages, which also wrote it, are no longer opened.
class GameOptions {
public:
  // Once a pass, before the game's own step: writes and applies what differs, as retail's pages did.
  static void sync(Core &core);
};

} // namespace tomba

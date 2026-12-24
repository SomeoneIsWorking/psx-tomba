// The game's own options as settings of the port's menu (plan 0173): the settings file owns them and the guest's bytes
// follow it, whatever a loaded save put there.
#pragma once

#include "title_settings.h"

#include <span>

class Core;

namespace tomba1 {

class GameOptions {
public:
  // PSXPORT_TOMBA1_MESSAGE_SPEED (0 slow, 1 normal, 2 fast) and _MONO.
  static std::span<const psx::game::TitleIntSetting> settings();
  // At a frame start, before the guest tasks.
  static void follow(Core &core);
};

} // namespace tomba1

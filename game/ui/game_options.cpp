#include "ui/game_options.h"

#include "core.h"
#include "core/engine/engine.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "guest_call.h"

#include <lucent/log.h>

#include <array>
#include <cstdint>

namespace tomba {
namespace {

constexpr std::uint32_t kApplySound = 0x80075D58u; // (): speakers, CD mix and music volume from the live block

// The live option block 0x800FB160 (FUN_8007B328 sets its defaults) and the bytes OptionsMenu_commit (0x8007B38C)
// keeps in the save. Reference: tomba2-decomp docs/notes/pause-and-options-menus.md.
struct Option {
  GameOption id;
  std::uint32_t live;
  std::uint32_t saved;
  const char *name;
  bool sound;
};

constexpr std::array<Option, kGameOptions> kOptions{{
    {GameOption::MessageSpeed, 0x800FB161u, 0x800BF8A3u, "message speed", false},
    {GameOption::VoicesOff, 0x800FB162u, 0x800BFE4Eu, "voices off", false},
    {GameOption::Mono, 0x800FB163u, 0x800BFE4Fu, "mono", true},
    {GameOption::MusicVolume, 0x800FB164u, 0x800BF88Au, "music volume", true},
    {GameOption::EffectsVolume, 0x800FB165u, 0x800BF88Bu, "effects volume", true},
    {GameOption::PadLayout, 0x800FB166u, 0x800BFE4Cu, "pad layout", false},
}};

} // namespace

void GameOptions::sync(Core &core) {
  bool sound = false;
  for (const Option &option : kOptions) {
    const std::uint8_t wanted = ModSettings::gameOption(option.id);
    const std::uint8_t held = core.mem_r8(option.live);
    if (held == wanted) {
      continue;
    }
    core.mem_w8(option.live, wanted);
    core.mem_w8(option.saved, wanted);
    sound = sound || option.sound;
    if (option.id == GameOption::PadLayout) {
      eng(&core).seedDirectionMasks(wanted != 0u);
    }
    lucent::info("game-options", "{}: {} -> {}", option.name, held, wanted);
  }
  if (sound) {
    psx::cpu::callGuestNow(core, __func__, kApplySound);
  }
}

} // namespace tomba

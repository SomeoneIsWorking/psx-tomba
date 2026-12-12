#include "entry/main_handoff.h"

#include "disc_executable.h"
#include "entry/identity.h"
#include "game.h"
#include "ui/arabic_patch.h"

#include <cstdlib>
#include <lucent/log.h>

namespace tomba {

void loadMainExecutable(Game &game) {
  psx::cpu::PsxExeLoadResult loaded = psx::game::loadDiscExecutable(game, title::mainExecutableIdentity());
  arabic_patch::set(false);
  if (!loaded) {
    // Not the retail executable: the fan Arabic translation's is the one other MAIN.EXE the port knows.
    psx::cpu::PsxExeLoadResult arabic = psx::game::loadDiscExecutable(game, title::arabicMainExecutableIdentity());
    if (arabic) {
      loaded = std::move(arabic);
      arabic_patch::set(true);
      lucent::info("tomba-handoff", "MAIN.EXE is the fan Arabic translation's: its own text code draws the text");
      arabic_patch::adjustText(game.core);
    }
  }
  if (!loaded) {
    lucent::error("tomba-handoff", "cannot boot MAIN.EXE from the disc: {}", loaded.detail);
    std::abort();
  }
  lucent::info("tomba-handoff",
               "loaded MAIN.EXE from the disc: entry 0x{:08X} text 0x{:08X}+0x{:X}",
               loaded.image.entry,
               loaded.image.textAddress,
               loaded.image.textBytes);
}

} // namespace tomba

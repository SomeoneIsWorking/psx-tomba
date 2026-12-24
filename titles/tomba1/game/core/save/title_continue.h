// title_continue.h — the title menu leads with CONTINUE, selected, when the card holds a Tomba! save.
#pragma once

#include "mesh_draw.h"

#include <cstdint>
#include <optional>

class Core;

namespace tomba1 {

// The title menu (loopTitleScreen 0x80019E68, state 3) turns a carousel of words (OPTSUB00 titleDrawMenuCarousel
// 0x800E8E78, the glyph ring 0x800E95E4) with the pad's left and right and starts the chosen one with Cross or Start:
// NEW GAME, LOAD GAME, OPTIONS. With a save on the card CONTINUE comes first and is selected. Left and right are taken
// after updatePadInput (0x800223E0) builds the pressed word 0x1F8001FC, and the guest's selection byte is kept on
// the item retail starts: CONTINUE starts LOAD GAME's way (gameMainTask with the load flag), and its load
// (gameLoadSaveState 0x8001A774, state 0) then takes the newest save instead of the card page and goes on at state 3,
// where the guest starts the field.
class TitleContinue {
public:
  static bool installResident(const InstallOverride &install);
  // Binds the carousel when OPTSUB00's content lands.
  static bool installOverlay(const InstallOverride &install, std::uint64_t content);

  // Once per frame, before the scheduled tasks run.
  void beforeTasks(Core &core);
  // A loaded state replaced the game: the next title menu looks at the card anew.
  void forget() {
    scanned_ = false;
    armed_ = false;
  }

private:
  static void padInput(Core *core);
  static void carousel(Core *core);
  void menuInput(Core &core);
  void draw(Core &core, std::uint32_t angle) const;

  std::optional<int> file_; // the save CONTINUE loads; none when the menu is retail's
  bool scanned_ = false;
  int item_ = 0;
  bool armed_ = false;
};

} // namespace tomba1

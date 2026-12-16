// game/scene/area_autosave.h — the autosave on an area change: the state image written through CRD's own save ops to
// a card file of the autosave's own, then kept with its backups by psxport's CardAutosave.
#pragma once

#include <cstdint>

class Core;

namespace tomba::scene {

class AreaAutosave {
public:
  // A pass of the field transition machine (sm[0x4a] 5, every transition type): the next arrival autosaves.
  void arm() {
    due_ = true;
  }
  // An area machine's init (sm[0x4e] 0: the pool, Tomba's spawn FUN_800783DC) has run: a due autosave is written.
  void arrived(Core &core);
  // The save the game-over SAVE makes: the entry's start position (FUN_80078824), then the save page's ops with CRD in
  // the AREA slot, which is restored after as the in-game card pages restore it. Ordinary play only.
  static void write(Core &core);

private:
  bool due_ = false;
};

} // namespace tomba::scene

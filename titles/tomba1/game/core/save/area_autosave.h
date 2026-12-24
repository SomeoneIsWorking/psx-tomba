// area_autosave.h — Tomba! 1 autosaves each arrival through a door, to a card file of the autosave's own.
#pragma once

class Core;

namespace tomba1 {

// A door (and the warp, which takes the door's way) hands the gameplay record to the transition machine 7
// (0x8001CFCC), which fades, loads and enters the destination; the arrival is the destination's field machine running
// (DevWarp::fieldRunning). Each arrival writes the save DSPSUB2's save would make there (SaveFile) to the autosave's
// own file (CardAutosave::slot), which psxport keeps with its backups. A load or a new game starts the field without
// machine 7, so neither autosaves.
class AreaAutosave {
public:
  // Once per frame, after the scheduled tasks ran.
  void afterTasks(Core &core);

  // Whether an arrival is due, for a machine state.
  bool transiting() const {
    return transiting_;
  }
  void resume(bool transiting) {
    transiting_ = transiting;
  }

private:
  static void write(Core &core);

  bool transiting_ = false;
};

} // namespace tomba1

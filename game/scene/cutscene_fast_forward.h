// game/scene/cutscene_fast_forward.h — holding Dash (Square) runs a cutscene faster (plan 0066).
#pragma once

#include <cstdint>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

class CutsceneFastForward {
public:
  // Logic passes per presented frame while the hold runs.
  static constexpr int kPasses = 4;
  // FUN_8007D594, the dialog box step (tomba2-decomp docs/notes/dialog-box.md).
  static constexpr std::uint32_t kDialogBoxStep = 0x8007D594u;

  // Once a frame: the FUN_80050B08 passes the frame driver runs, kPasses while held, else 1.
  int passes(Core &core);
  // The letterbox is open and Square, let go since it opened, is held: a dash that runs into a scene, or the touch
  // screen's Dash left on, does not speed it up.
  bool held() const {
    return held_;
  }
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  bool released_ = false; // Square was up at some point in this scene
  bool held_ = false;
};

} // namespace tomba

// game/scene/cutscene_fast_forward.h — holding the dialog's confirm button runs a cutscene faster (plan 0066).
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

  // The letterbox is open and the confirm button is held.
  static bool held(Core &core);
  // FUN_80050B08 passes the frame driver runs this frame: kPasses while held, else 1.
  static int passes(Core &core);
  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

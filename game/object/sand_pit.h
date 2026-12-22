// game/object/sand_pit.h — the sorting room's sand pit (A02), filled by the barrow (plan 0165).
#pragma once

class Core;

namespace tomba {
namespace native {
class NativeOverrideCatalog;
} // namespace native

class SandPit {
public:
  // FUN_80118590: the pit's behaviour. A load poured in announces itself, raises the sand one step and, as the third,
  // fills the pit; with ModSettings::quickSandPit any load is that third one.
  static void step(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

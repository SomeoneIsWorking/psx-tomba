// game/player/pig_speech.h — whether the Circus Village's pigs understand Tomba.
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

// A07's talkers ask four leaves: two say whether he is understood, and complete the event for it, and two pick the
// line, a fixed one when he is not. One of each pair also takes the bit that the village is cured, when anybody is
// understood. The Pig suits speak it (0x180, SuitAbility::Speak).
class PigSpeech {
public:
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  template <bool kCuredCounts> static void understood(Core *core); // FUN_80130CF8, FUN_80130D44: () -> 0 or 1
  template <bool kCuredCounts> static void line(Core *core);       // FUN_80130D80, FUN_80130DD8: (line)
};

} // namespace tomba

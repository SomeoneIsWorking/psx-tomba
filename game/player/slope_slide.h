// game/player/slope_slide.h — Tomba's slide down a slide floor (mode 0x33) in areas whose overlay has none.
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

// FUN_80058918 runs mode 0x33 only in area 5 (FUN_8010F948, A05.BIN) and area 18; elsewhere the mode does nothing and
// a slide floor (Tomba_surfaceMode) would hold Tomba in place. There the dispatch runs area 5's slide (issue 0102):
// substate 0 starts it down the pitch, 1 slides, 2 hops off its end at speed, 3 lands, 4 slows to a stop.
class SlopeSlide {
public:
  static void dispatch(Core *core); // FUN_80058918

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

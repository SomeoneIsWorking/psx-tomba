// The footprint pattern behind the memory card pages: CRD 0x8018D418(browser) draws the page's caption and prompts and
// lays the pattern over the 4:3 picture; under a widening this continues it to both edges.
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::scene {

class CardPagePattern {
public:
  static void draw(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::scene

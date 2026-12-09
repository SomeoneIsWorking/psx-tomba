// game/render/gradient_backdrop.h — the overlay skies of gouraud bands hung from the camera pitch: A0E's boss arena
// FUN_80114178 and A0L's ending skies FUN_8010BB64 (day) and FUN_8010BCA8 (dusk).
#pragma once

#include <cstdint>

struct Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::render {

class GradientBackdrop {
public:
  enum class Sky : std::uint8_t {
    A0eArena, // FUN_80114178: four bands at the background bucket, their draw mode, then FUN_80111E14
    A0lDay,   // A0L FUN_8010BB64: four bands at the background bucket, a leaf with no draw mode
    A0lDusk,  // A0L FUN_8010BCA8: three bands one bucket nearer, then their draw mode there
  };
  // The sky's bands across the draw window in the guest's frame, as its retail body draws them over [0, 320).
  static void draw(Core *c, Sky sky);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::render

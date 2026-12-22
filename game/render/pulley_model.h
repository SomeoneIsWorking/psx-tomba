// game/render/pulley_model.h — PulleyModel: the mine's hanging pulleys as solids under ModSettings::solidObjects (plan
// 0164).
#pragma once

#include <cstdint>

struct Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::render {

// A01's pulleys (behaviours 0x80126C1C and 0x80126D50) are three models: a strap of flat sheets over the wheel, the
// wheel as two pictures of its cheeks back to back, and the cable they hang from as one flat strip. The pair placed
// without the cable part gets the same cable.
class PulleyModel {
public:
  // FUN_80132DC0(a0 model, a1 ordering table), A01's model drawer, under the part's transform in the GTE.
  static constexpr std::uint32_t kDraw = 0x80132DC0u;
  // The solids' own draw site, host-only (no guest function starts at an odd address): each tests and writes depth.
  static constexpr std::uint32_t kSite = kDraw | 1u;

  // False, nothing drawn, for a model that is not a pulley's.
  static bool draw(Core &core, std::uint32_t model, std::uint32_t ot);
  static void markDepth(Core &core);
  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::render

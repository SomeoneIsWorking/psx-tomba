// game/object/sand_pit.cpp — SandPit, see sand_pit.h.
#include "object/sand_pit.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "execution_exit.h"
#include "native_dispatch.h"
#include "overrides/native_override_catalog.h"

#include <cstdint>

namespace tomba {
namespace {

constexpr std::uint32_t kStep = 0x80118590u;
// The loads in the pit, saved with the game; bit 7 marks its first-look message shown, and stays set once filled.
constexpr std::uint32_t kLoads = 0x800BF9C7u;
constexpr std::uint32_t kSeen = 0x80u;
constexpr std::uint32_t kLastLoad = 2u; // the count the third load finds
constexpr std::uint32_t kState = 0x04u;
constexpr std::uint8_t kOpen = 1u;
constexpr std::uint32_t kPoured = 0x2Bu; // set by the barrow for one step

} // namespace

void SandPit::step(Core *core) {
  const std::uint32_t pit = core->r[4];
  const std::uint32_t loads = core->mem_r8(kLoads);
  if (ModSettings::quickSandPit() && core->mem_r8(pit + kState) == kOpen && core->mem_r8(pit + kPoured) == 1u &&
      (loads & ~kSeen) < kLastLoad) {
    core->mem_w8(kLoads, static_cast<std::uint8_t>((loads & kSeen) | kLastLoad));
  }
  psx::cpu::callOriginalToReturn(*core, kStep, psx::cpu::ExecutionBudget::currentTurn(*core), "SandPit::step");
}

void SandPit::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A02", kStep, "SandPit::step", &SandPit::step);
}

} // namespace tomba

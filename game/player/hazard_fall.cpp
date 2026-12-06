#include "player/hazard_fall.h"

#include "camera/camera_guest_math.h"
#include "core.h"
#include "entry/mod_settings.h"
#include "guest_call.h"
#include "native_dispatch.h"
#include "overrides/native_override_catalog.h"
#include "player/tomba_state.h"
#include "player/tomba_step.h"

namespace tomba {
namespace {

using namespace tomba_field;
using namespace tomba_call;

constexpr std::uint32_t kDeathFloorStep = 0x800678E8u;
// Tomba_waterFall's step 0 skips its damage while this is set.
constexpr std::uint32_t kNoFallDamage = 0x800BFAD7u;
constexpr std::uint16_t kHurtSound = 0x23u;
constexpr std::uint16_t kDeathSound = 0x24u;
constexpr std::uint8_t kFallStarted = 1u; // 0x800BF80D: the fall's first step
constexpr std::int16_t kFallClock = 3;

// Substate 5's step 0 with Tomba_waterFallDamage's outcome where it zeroes vitality: one point, the hurt sound
// unless that point was the last, and the shown vitality following. The rest is the retail step.
class DeathFloorVoidOut : TombaStep {
public:
  explicit DeathFloorVoidOut(Core &core) : TombaStep(core, "HazardFall::deathFloorStep") {}

  void firstStep() {
    if (core_.mem_r8(kNoFallDamage) == 0) {
      call(kDamage, tomba_, 1u);
    }
    call(kSfxTrigger, s16(kVitality) == 0 ? kDeathSound : kHurtSound, 0u, 0u);
    core_.mem_w8(player::kGateBF80C, kFallStarted);
    setU16(kVitalityShown, u16(kVitality));
    call(kSurfaceReset, tomba_);
    call(camera::guestmath::kShakeFx, 0u, 0x81u, 0x81u, 0xFu);
    setU16(kStepClock, static_cast<std::uint16_t>(kFallClock));
    stepSubstate();
  }
};

void runOriginal(Core &core) {
  psx::cpu::callOriginalToReturn(
      core, kDeathFloorStep, psx::cpu::ExecutionBudget::currentTurn(core), "HazardFall::deathFloorStep");
}

} // namespace

void HazardFall::deathFloorStep(Core *core) {
  // Retail's step 0 falls through to step 1 in the same call, so after the native step 0 the original runs on.
  const std::uint32_t tomba = core->r[4];
  if (ModSettings::pitVoidOut() && core->mem_r8(tomba + kSubstate) == 0) {
    DeathFloorVoidOut(*core).firstStep();
    core->r[4] = tomba; // a0 is caller-saved across the guest calls
  }
  runOriginal(*core);
}

void HazardFall::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kDeathFloorStep, "HazardFall::deathFloorStep", &HazardFall::deathFloorStep);
}

} // namespace tomba

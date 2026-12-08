#include "player/weapon_swing.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "native_dispatch.h"
#include "overrides/native_override_catalog.h"
#include "player/actor_tomba.h"
#include "player/tomba_step.h"

#include <cstdint>

namespace tomba {
namespace {

constexpr std::uint32_t kSwingStart = 0x80069BECu;
constexpr const char *kOwner = "WeaponSwing::start";

// The weapon's fields.
constexpr std::uint32_t kAim = 0x46u;        // G+0x14A at the spawn
constexpr std::uint32_t kPitch = 0x6Au;      // the flight's pitch: y by sin, along the heading by cos
constexpr std::uint32_t kModelPitch = 0x58u; // the model's x angle, the pitch at the start

constexpr std::uint8_t kNoSide = 2u;
constexpr std::uint8_t kUp = 4u;
constexpr std::uint8_t kDown = 8u;
constexpr std::uint16_t kPitchDown = 0x400u;         // a quarter turn below level
constexpr std::uint16_t kPitchDiagonalDown = 0x1C0u; // retail's diagonal up (0xE40) mirrored below level

} // namespace

void WeaponSwing::start(Core *core) {
  const std::uint32_t weapon = core->r[4];
  const std::uint8_t aim = core->mem_r8(weapon + kAim);
  psx::cpu::callOriginalToReturn(*core, kSwingStart, psx::cpu::ExecutionBudget::currentTurn(*core), kOwner);
  // On the ground a swing aimed down strikes the floor at once and is lost, so it stays level there.
  const bool airborne = core->mem_r8(player::ActorTomba::G_ADDR + tomba_field::kAirState) != 0u;
  if (!ModSettings::downAttacks() || !airborne || (aim & kDown) == 0u || (aim & kUp) != 0u) {
    return;
  }
  const std::uint16_t pitch = (aim & kNoSide) != 0u ? kPitchDown : kPitchDiagonalDown;
  core->mem_w16(weapon + kPitch, pitch);
  core->mem_w16(weapon + kModelPitch, pitch);
}

void WeaponSwing::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kSwingStart, kOwner, &WeaponSwing::start, psx::cpu::NativeReturn::Void);
}

} // namespace tomba

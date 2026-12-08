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

// The weapon's fields.
constexpr std::uint32_t kAim = 0x46u;        // G+0x14A at the spawn
constexpr std::uint32_t kPitch = 0x6Au;      // the flight's pitch: y by sin, along the heading by cos
constexpr std::uint32_t kModelPitch = 0x58u; // the blackjack's model x angle, the pitch at the start

constexpr std::uint8_t kNoSide = 2u;
constexpr std::uint8_t kUp = 4u;
constexpr std::uint8_t kDown = 8u;

// A start and its down pitches: each family's own up and diagonal-up pitches mirrored below level.
struct SwingStart {
  std::uint32_t address;
  const char *owner;
  std::uint16_t down;
  std::uint16_t diagonalDown;
  bool setsModelPitch;
};

constexpr SwingStart kBlackjack{0x80069BECu, "WeaponSwing::blackjack", 0x400u, 0x1C0u, true};  // up 0xC00, 0xE40
constexpr SwingStart kBoomerang{0x8006B124u, "WeaponSwing::boomerang", 0x3E0u, 0x1C0u, false}; // up 0xC20, 0xE40
constexpr SwingStart kKind11{0x8006923Cu, "WeaponSwing::kind11", 0x400u, 0x180u, false};       // up 0xC00, 0xE80

void startAimed(Core *core, const SwingStart &start) {
  const std::uint32_t weapon = core->r[4];
  const std::uint8_t aim = core->mem_r8(weapon + kAim);
  psx::cpu::callOriginalToReturn(*core, start.address, psx::cpu::ExecutionBudget::currentTurn(*core), start.owner);
  // On the ground a swing aimed down strikes the floor at once and is lost, so it stays level there.
  const bool airborne = core->mem_r8(player::ActorTomba::G_ADDR + tomba_field::kAirState) != 0u;
  if (!ModSettings::downAttacks() || !airborne || (aim & kDown) == 0u || (aim & kUp) != 0u) {
    return;
  }
  const std::uint16_t pitch = (aim & kNoSide) != 0u ? start.down : start.diagonalDown;
  core->mem_w16(weapon + kPitch, pitch);
  if (start.setsModelPitch) {
    core->mem_w16(weapon + kModelPitch, pitch);
  }
}

} // namespace

void WeaponSwing::blackjack(Core *core) {
  startAimed(core, kBlackjack);
}
void WeaponSwing::boomerang(Core *core) {
  startAimed(core, kBoomerang);
}
void WeaponSwing::kind11(Core *core) {
  startAimed(core, kKind11);
}

void WeaponSwing::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kBlackjack.address, kBlackjack.owner, &WeaponSwing::blackjack, psx::cpu::NativeReturn::Void);
  natives.declare(kBoomerang.address, kBoomerang.owner, &WeaponSwing::boomerang, psx::cpu::NativeReturn::Void);
  natives.declare(kKind11.address, kKind11.owner, &WeaponSwing::kind11, psx::cpu::NativeReturn::Void);
}

} // namespace tomba

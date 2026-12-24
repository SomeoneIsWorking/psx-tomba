// game/ai/boss_fight.cpp — BossFight. See boss_fight.h.
#include "ai/boss_fight.h"

#include "blob_codec.h"
#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "native_dispatch.h"
#include "overrides/native_override_catalog.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace tomba {
namespace {

constexpr std::array<BossArena, 6> kArenas{{
    {.image = "A0A", .area = 10, .pigTick = 0x8010F238u, .tombaContact = 0x8010944Cu},
    {.image = "A0B", .area = 11, .pigTick = 0x8010FC1Cu, .tombaContact = 0x801093F4u},
    {.image = "A0C", .area = 12, .pigTick = 0x80110FE8u, .tombaContact = 0x8010940Cu},
    {.image = "A0D", .area = 13, .pigTick = 0x8010FEBCu, .tombaContact = 0x8010943Cu},
    {.image = "A0E", .area = 14, .pigTick = 0x8010F9B4u, .tombaContact = 0x80109440u},
    {.image = "A0F", .area = 15, .pigTick = 0x801123F0u, .tombaContact = 0x80109458u},
}};

constexpr std::uint32_t kArea = 0x800BF870u;
constexpr std::uint32_t kPigSlot = 0x1F80024Cu;
constexpr std::uint32_t kBagSlot = 0x1F800248u;
constexpr std::uint32_t kBattlePhase = 0x1F800246u; // 0 fight, 1 held, 2 thrown, 3 in the bag
constexpr std::uint32_t kContactAngle = 0x1F80009Cu;

// The pig's fields.
constexpr std::uint32_t kContactClass = 0u; // 3 knocked, 4 thrown, 10 in the bag
constexpr std::uint32_t kState = 4u;        // 0 intro, 1 fighting, 2 handled
constexpr std::uint32_t kMode = 5u;
constexpr std::uint32_t kStep = 6u;
constexpr std::uint32_t kKnockHeading = 0x2Bu;
constexpr std::uint32_t kSideByte = 0x5Fu;
constexpr std::uint32_t kFacing = 0x60u;
constexpr std::uint32_t kThrowsLeft = 0x6Eu;
constexpr std::uint32_t kPosX = 0x2Eu;
constexpr std::uint32_t kPosZ = 0x36u;
constexpr std::uint32_t kReach = 0x80u;
constexpr std::uint32_t kShielded = 0xBFu; // A0E's pig under its water shield
constexpr std::uint32_t kBagCaught = 0x29u;

constexpr std::uint8_t kFighting = 1u;
constexpr std::uint8_t kHandled = 2u;
constexpr std::uint8_t kDecide = 0u;        // state 1: picks the next attack
constexpr std::uint8_t kBurrow = 1u;        // state 1: digs, comes up at the table spot nearest Tomba
constexpr std::uint8_t kIdle = 4u;          // state 1: stands, never dodges
constexpr std::uint32_t kIdleClock = 0x40u; // s16: the idle leaves for the decide mode when it runs out
// A stunned pig idles this many logic frames (5 s), long enough to reach it from any spot it comes up at.
constexpr std::uint16_t kStunIdleFrames = 150;
constexpr std::uint8_t kHeld = 1u;   // state 2
constexpr std::uint8_t kThrown = 3u; // state 2
constexpr std::uint8_t kThrownClass = 4u;
constexpr std::uint8_t kKnockedClass = 3u;
constexpr std::uint8_t kInBagClass = 10u;
constexpr std::uint8_t kInBagPhase = 3u;
constexpr std::uint8_t kBagStep = 2u; // thrown step 2: shrinks into the bag

// Tomba's fields.
constexpr std::uint32_t kTombaX = 0x2Eu;
constexpr std::uint32_t kTombaZ = 0x36u;
constexpr std::uint32_t kTombaHeading = 0x2Bu;
constexpr std::uint32_t kApexLatch = 0x144u; // 1 landing from a jump, 2 stomping
constexpr std::uint32_t kSuit = 0x17Eu;
constexpr std::uint16_t kSuitNoPush = 0x200u;

constexpr std::uint32_t kClassifyBodyContact = 0x8001F40Cu; // (Tomba, actor, 1): <0 none, else the contact class
constexpr std::uint32_t kAngleCmp = 0x80077768u;
constexpr std::uint32_t kBiteStart = 0x8001FDB4u; // Tomba_biteStart (actor, hold, mode, frames)
constexpr std::uint32_t kRcos = 0x80083F50u;
constexpr std::uint32_t kRsin = 0x80083E80u;
constexpr std::uint32_t kKnockBack = 0x80022D08u; // (Tomba, actor, 1, 0): Tomba hurt by the touch
constexpr std::uint32_t kContactFrameSize = 0x28u;
constexpr int kTrigShift = 12;
constexpr std::uint32_t kHalfTurn = 0x800u;
constexpr std::uint8_t kWaterArea = 14u;

constexpr const char *kTickOwner = "BossFight::pigTick";
constexpr const char *kContactOwner = "BossFight::tombaContact";

std::uint8_t area(Core &core) {
  return core.mem_r8(kArea);
}

// EvilPig_tombaContact (A0A FUN_8010944C) with its grab while the pig still has hit points made the stomp's knock.
class Contact {
public:
  Contact(Core &core, bool stunned) : core_(core), tomba_(core.r[4]), pig_(core.r[5]), stunned_(stunned) {}

  void run() {
    const auto contact = static_cast<std::int32_t>(result(kClassifyBodyContact, tomba_, pig_, 1u));
    if (contact < 0) {
      return;
    }
    const std::uint32_t towardTomba = (core_.mem_r32(kContactAngle) & 0xFFFFu) + kHalfTurn;
    const std::uint32_t side = result(kAngleCmp,
                                      static_cast<std::int16_t>(towardTomba),
                                      static_cast<std::int16_t>(core_.mem_r16(pig_ + kFacing)),
                                      1u);
    core_.mem_w8(pig_ + kSideByte, static_cast<std::uint8_t>(side + 2u));
    const std::uint32_t angle = core_.mem_r32(kContactAngle);
    const std::uint8_t latch = core_.mem_r8(tomba_ + kApexLatch);
    if (latch == 1u) {
      if ((area(core_) != kWaterArea || core_.mem_r8(pig_ + kShielded) == 0u) &&
          (core_.mem_r8(pig_ + kContactClass) & 0x18u) == 0u && contact < 2) {
        if (stunned_) {
          call(kBiteStart, pig_, 6u, 3u, 0x1Eu);
        } else {
          stomp(angle);
        }
        return;
      }
    } else if (latch == 2u) {
      stomp(angle);
      return;
    }
    if ((core_.mem_r16(tomba_ + kSuit) & kSuitNoPush) != 0u) {
      return;
    }
    pushApart();
    core_.mem_w8(tomba_ + kTombaHeading, static_cast<std::uint8_t>(static_cast<std::int32_t>(angle) >> 4));
    call(kKnockBack, tomba_, pig_, 1u, 0u);
  }

private:
  // The stomp: the pig is knocked, or pushed clear when it cannot be.
  void stomp(std::uint32_t angle) {
    if ((core_.mem_r8(pig_ + kContactClass) & 10u) == 0u) {
      core_.mem_w8(pig_ + kContactClass, kKnockedClass);
      core_.mem_w8(pig_ + kState, kHandled);
      core_.mem_w8(pig_ + kMode, 0);
      core_.mem_w8(pig_ + kStep, 0);
      core_.mem_w8(pig_ + kKnockHeading, static_cast<std::uint8_t>(static_cast<std::int32_t>(angle + kHalfTurn) >> 4));
      return;
    }
    if ((core_.mem_r16(tomba_ + kSuit) & kSuitNoPush) == 0u) {
      pushApart();
    }
  }

  // The pig set on the contact circle about Tomba.
  void pushApart() {
    const std::int32_t reach = static_cast<std::int16_t>(core_.mem_r16(tomba_ + kReach)) +
                               static_cast<std::int16_t>(core_.mem_r16(pig_ + kReach));
    const auto c = static_cast<std::int32_t>(result(kRcos, core_.mem_r32(kContactAngle)));
    const auto s = static_cast<std::int32_t>(result(kRsin, core_.mem_r32(kContactAngle)));
    core_.mem_w16(pig_ + kPosX,
                  static_cast<std::uint16_t>(core_.mem_r16(tomba_ + kTombaX) - ((c * reach) >> kTrigShift)));
    core_.mem_w16(pig_ + kPosZ,
                  static_cast<std::uint16_t>(core_.mem_r16(tomba_ + kTombaZ) + ((s * reach) >> kTrigShift)));
  }

  template <typename... Args> void call(std::uint32_t address, Args... args) {
    psx::cpu::callGuestNow(core_, kContactOwner, address, args...);
  }
  template <typename... Args> std::uint32_t result(std::uint32_t address, Args... args) {
    return psx::cpu::callGuestNowResult(core_, kContactOwner, address, args...);
  }

  Core &core_;
  std::uint32_t tomba_;
  std::uint32_t pig_;
  bool stunned_;
};

const BossArena *arenaAt(std::uint8_t at) {
  for (const BossArena &a : kArenas) {
    if (a.area == at) {
      return &a;
    }
  }
  return nullptr;
}

template <std::size_t I> void pigTick(Core *core) {
  if (ModSettings::bossFights()) {
    sessionOf(core).bossFight.beforeTick(*core, core->r[4]);
  }
  psx::cpu::callOriginalToReturn(*core, kArenas[I].pigTick, psx::cpu::ExecutionBudget::currentTurn(*core), kTickOwner);
}

template <std::size_t I> void tombaContact(Core *core) {
  if (!ModSettings::bossFights()) {
    psx::cpu::callOriginalToReturn(
        *core, kArenas[I].tombaContact, psx::cpu::ExecutionBudget::currentTurn(*core), kContactOwner);
    return;
  }
  psx::cpu::PreservedReturnAddress returnAddress(*core);
  psx::cpu::GuestFrameScope frame(*core, core->r[psx::cpu::kSp] - kContactFrameSize);
  Contact(*core, sessionOf(core).bossFight.stunned()).run();
}

template <std::size_t... I>
void declareArenas(native::NativeOverrideCatalog &natives, std::index_sequence<I...> /*arenas*/) {
  (natives.declareOverlay(kArenas[I].image, kArenas[I].pigTick, kTickOwner, &pigTick<I>, psx::cpu::NativeReturn::Void),
   ...);
  (natives.declareOverlay(
       kArenas[I].image, kArenas[I].tombaContact, kContactOwner, &tombaContact<I>, psx::cpu::NativeReturn::Void),
   ...);
}

} // namespace

std::optional<BossArena> BossFight::arena(std::uint8_t at) {
  if (const BossArena *a = arenaAt(at)) {
    return *a;
  }
  return std::nullopt;
}

std::optional<BossFight::Gauge> BossFight::gauge(Core &core) const {
  if (!ModSettings::bossFights() || arenaAt(area(core)) == nullptr || pig_ == 0u || area_ != area(core) ||
      core.mem_r32(kPigSlot) != pig_ || core.mem_r8(pig_ + kState) == 0u) {
    return std::nullopt;
  }
  return Gauge{.left = hitPoints_, .full = ModSettings::bossHitPoints()};
}

// The hit points at or below which the pig is stunned for the throw that leaves `throwsLeft - 1`: the bar split
// into one equal part per throw, rounded down. A hit that crosses several marks owes a stun for each.
int BossFight::stunMark(int throwsLeft) const {
  return (ModSettings::bossHitPoints() * std::max(throwsLeft - 1, 0)) / std::max<int>(throws_, 1);
}

void BossFight::save(psx::platform::BlobWriter &out) const {
  out.u32(pig_);
  out.u8(area_);
  out.u32(static_cast<std::uint32_t>(static_cast<std::int32_t>(throwsLeft_)));
  out.u32(static_cast<std::uint32_t>(throws_));
  out.u32(static_cast<std::uint32_t>(hitPoints_));
  out.boolean(stunned_);
  out.boolean(idleStarting_);
  out.boolean(idled_);
}

void BossFight::load(psx::platform::BlobReader &in) {
  pig_ = in.u32();
  area_ = in.u8();
  throwsLeft_ = static_cast<std::int16_t>(in.u32());
  throws_ = static_cast<int>(in.u32());
  hitPoints_ = static_cast<int>(in.u32());
  stunned_ = in.boolean();
  idleStarting_ = in.boolean();
  idled_ = in.boolean();
}

void BossFight::beforeTick(Core &core, std::uint32_t pig) {
  const std::uint8_t state = core.mem_r8(pig + kState);
  const auto throwsLeft = static_cast<std::int16_t>(core.mem_r16(pig + kThrowsLeft));
  if (pig != pig_ || area(core) != area_ || state == 0u) {
    const bool fresh = pig != pig_ || area(core) != area_;
    pig_ = pig;
    area_ = area(core);
    hitPoints_ = ModSettings::bossHitPoints();
    throws_ = 0;
    if (fresh) {
      lucent::info("boss", "fight: area {} throws left {} hit points {}", area_, throwsLeft, hitPoints_);
    }
  }
  // The pig's own throws to capture, the most it has had left: its state 0 sets them, each catch lowers them. A fight
  // joined later (a loaded state) counts from there.
  throws_ = std::max<int>(throws_, throwsLeft);
  if (throwsLeft != throwsLeft_) {
    throwsLeft_ = throwsLeft;
    idleStarting_ = false;
    idled_ = false;
    stunned_ = hitPoints_ <= stunMark(throwsLeft_);
    lucent::info("boss",
                 "phase: throws left {}, stunned at {}, {} left{}",
                 throwsLeft_,
                 stunMark(throwsLeft_),
                 hitPoints_,
                 stunned_ ? ", stunned" : "");
  }
  stunned_ = hitPoints_ <= stunMark(throwsLeft_);
  const std::uint8_t mode = core.mem_r8(pig + kMode);
  const std::uint8_t step = core.mem_r8(pig + kStep);
  if (state == kHandled) {
    if (mode == kThrown && step == 1u && core.mem_r8(pig + kContactClass) == kThrownClass && stunned_) {
      // The bag's own catch from here: what its contact writes on a throw that lands.
      core.mem_w8(core.mem_r32(kBagSlot) + kBagCaught, 1);
      core.mem_w8(pig + kContactClass, kInBagClass);
      core.mem_w8(pig + kState, kHandled);
      core.mem_w8(pig + kStep, kBagStep);
      core.mem_w8(pig + kMode, kThrown);
      core.mem_w8(kBattlePhase, kInBagPhase);
      lucent::info("boss", "throw lands in the bag");
    } else if (mode != kHeld && mode != kThrown && step == 0u && !stunned_ && hitPoints_ > 0) {
      --hitPoints_;
      stunned_ = hitPoints_ <= stunMark(throwsLeft_);
      lucent::info("boss", "hit (knock mode {}): {} left{}", mode, hitPoints_, stunned_ ? ", stunned" : "");
    }
    return;
  }
  if (state != kFighting || !stunned_) {
    return;
  }
  // Stunned, the pig never attacks: its idle, lasting kStunIdleFrames, stands in for each attack or decide it starts;
  // the decide that follows an idle digs instead, to come up at the table spot nearest Tomba.
  if (mode == kIdle && step != 0u && idleStarting_) {
    core.mem_w16(pig + kIdleClock, kStunIdleFrames);
    idleStarting_ = false;
    idled_ = true;
    return;
  }
  if (step != 0u) {
    return;
  }
  if (mode == kDecide && idled_) {
    core.mem_w8(pig + kMode, kBurrow);
    idled_ = false;
  } else if (mode != kBurrow) {
    core.mem_w8(pig + kMode, kIdle);
    idleStarting_ = true;
  }
}

void BossFight::registerOverrides(native::NativeOverrideCatalog &natives) {
  declareArenas(natives, std::make_index_sequence<kArenas.size()>{});
}

} // namespace tomba

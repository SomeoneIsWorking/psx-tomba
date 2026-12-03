#include "player/slope_slide.h"

#include "guest_abi.h"
#include "native_dispatch.h"
#include "overrides/native_override_catalog.h"
#include "player/tomba_step.h"
#include "world/area_entries.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace tomba {
namespace {

using namespace tomba_field;
using namespace tomba_call;

constexpr std::uint32_t kModeDispatch = 0x80058918u;
constexpr std::uint8_t kSlideMode = 0x33u;
// The areas whose overlay owns mode 0x33.
constexpr std::uint8_t kSlideArea = 5u;
constexpr std::uint8_t kSlideArea2 = 0x12u;

constexpr std::uint32_t kSurfaceReset = 0x80053D90u;
constexpr std::uint32_t kPoseReset = 0x80054E24u; // (Tomba, 0, 0)
constexpr std::uint32_t kLandStep = 0x8005314Cu;
constexpr std::uint32_t kApproach = 0x800776F8u; // (target, current, step) -> current moved toward target
constexpr std::uint32_t kModeEnd = 0x800551C4u;
constexpr std::uint32_t kYHigh = kY + 2u;    // the whole units of the 16.16 y
constexpr std::uint32_t kSlideClock = 0x40u; // counts 0..11
constexpr std::uint32_t kTurnTarget = 0x14Cu;
constexpr std::uint32_t kTurn = 0x14Eu;
constexpr std::uint32_t kTurning = 0x177u;
constexpr std::uint32_t kHopTimer = 0x172u;

constexpr std::int32_t kStartSpeed = 0x1400;
constexpr std::int32_t kSpeedNudge = 0x200;
constexpr std::int32_t kLaunchSpeed = 0x1500;
constexpr std::int32_t kMaxSpeed = 0x4000;
constexpr std::int32_t kHopSpeed = 0x2000;
constexpr std::int32_t kHopLift = -0x2000;
constexpr std::int32_t kMaxFall = 0x3E00;
constexpr std::int32_t kGravity = 0x200;
constexpr std::int32_t kHopDrag = 0xE0;
constexpr std::int32_t kStopDrag = 0xA0;
constexpr std::int32_t kStopMaxSpeed = 0x2400;
constexpr std::int32_t kStopBelow = 0xA00;
constexpr std::uint32_t kFacingRight = 0x40u;
constexpr std::uint32_t kFacingLeft = 0x7C0u;
constexpr std::uint32_t kTurnStep = 0x40u;
constexpr std::uint32_t kHalfTurn = 0x800u;
// G+0, Tomba's top-level state: area 5 sets 3 for the hop.
constexpr std::uint32_t kState = 0u;
constexpr std::uint8_t kHopState = 3u;
constexpr std::uint8_t kAirMode = 2u;
constexpr std::uint32_t kHopPose = 0x69u;
constexpr std::uint32_t kLandPose = 0x66u;

class Slide : public TombaStep {
public:
  explicit Slide(Core &core) : TombaStep(core, "SlopeSlide") {}

  void run() {
    switch (u8(kSubstate)) {
    case 0:
      start();
      slide();
      break;
    case 1:
      slide();
      break;
    case 2:
      hop();
      break;
    case 3:
      land();
      break;
    case 4:
      slowDown();
      break;
    default:
      break;
    }
    call(kModeEnd, tomba_);
  }

private:
  std::int32_t speed() const {
    return s16(kRunSpeed);
  }
  void setSpeed(std::int32_t value) {
    setU16(kRunSpeed, static_cast<std::uint32_t>(value));
  }
  void sink() {
    setU16(kYHigh, u16(kYHigh) + 8u);
  }
  void endMode() {
    setU8(kSubstate, 0);
    setU8(kPhase, 0);
  }

  void start() {
    setU8(kAirState, 0);
    setU8(0x146u, 0);
    call(kSurfaceReset, tomba_);
    call(kPoseReset, tomba_, 0u, 0u);
    setU16(kVelocityY, 0);
    setU16(kDropVelocity, 0);
    setU8(0x148u, 0);
    sink();
    call(kGroundCheck, tomba_);
    setU8(kLanded, 0);
    const std::int32_t pitch = s16(kPitch);
    if (pitch != 0) {
      setSpeed(pitch < 1 ? -kStartSpeed : kStartSpeed);
    } else if (speed() == 0) {
      setSpeed(u8(kSide) == 0 ? kStartSpeed : -kStartSpeed);
    } else {
      setSpeed(speed() < 1 ? speed() - kSpeedNudge : speed() + kSpeedNudge);
    }
    if (u8(kSide) == 0) {
      setU16(kTurnTarget, kFacingRight);
      setU16(kTurn, kFacingRight);
    } else {
      setU16(kTurnTarget, kFacingLeft);
      setU16(kTurn, static_cast<std::uint16_t>(-static_cast<std::int32_t>(kFacingRight)));
    }
    setU16(kSlideClock, 0);
    setU8(kFloor, u8(kSide) + 2u);
    setU8(0x149u, u8(kSide) + 2u);
    stepSubstate();
  }

  void slide() {
    const std::int16_t clock = s16(kSlideClock);
    setU16(kSlideClock, clock + 1);
    if (clock > 0xB) {
      setU16(kSlideClock, 0);
    }
    call(kVelocityIntegrate, tomba_, 0u);
    call(kSnapToRun, tomba_);
    call(kAnimationStep, tomba_);
    sink();
    setY(y() + (std::abs(speed()) / 2) * 0x100);
    call(kGroundCheck, tomba_);
    call(kDropStep, tomba_, 1u);
    setSpeed(static_cast<std::int16_t>(speed() + (s16(kPitch) >> 1)));
    face(speed() < 0 ? 1u : 0u);
    if (speed() > kMaxSpeed) {
      setSpeed(kMaxSpeed);
    } else if (speed() < -kMaxSpeed) {
      setSpeed(-kMaxSpeed);
    }
    if (u8(kLanded) == 0) {
      call(kStartFall, tomba_, 0u);
      return;
    }
    setU8(kSurfaceMode, 0);
    if (result(kJumpPressed) != 0u) {
      jumpOff();
      return;
    }
    if (result(kSurfaceModeStep, tomba_) != 0u && speed() != 0) {
      return;
    }
    if (std::abs(speed()) < kLaunchSpeed) {
      setU8(kSubstate, 4);
      setU8(kPhase, 0);
      return;
    }
    // Off the slide's end at speed: a hop.
    setSpeed(speed() < 0 ? -kHopSpeed : kHopSpeed);
    setU8(kSide, speed() < 0 ? 1u : 0u);
    setU8(kState, kHopState);
    setU16(kHopTimer, 0x1E);
    setU8(kSurfaceMode, 0);
    setU8(kPhase, 0);
    setU16(kVelocityY, static_cast<std::uint32_t>(kHopLift));
    stepSubstate();
    call(kSetAnimation, tomba_, kHopPose, 6u);
  }

  // Turns toward `side` (1 left), a step a frame, flipping G+0x147 when the turn completes.
  void face(std::uint32_t side) {
    if (u8(kSide) == side) {
      return;
    }
    setU8(kTurning, u8(kTurning) | 1u);
    const std::uint32_t target = side == 0u ? kFacingRight : kFacingLeft;
    const auto turned =
        static_cast<std::int16_t>(result(kApproach, target, static_cast<std::int32_t>(s16(kTurnTarget)), kTurnStep));
    setU16(kTurnTarget, static_cast<std::uint16_t>(turned));
    if (static_cast<std::uint32_t>(turned) == target) {
      setU8(kTurning, 0);
      setU16(kTurn, 0);
      setU8(kSide, 1u - u8(kSide));
    } else if (u8(kSide) == 0) {
      setU16(kTurn, static_cast<std::uint16_t>(turned));
    } else {
      setU16(kTurn, static_cast<std::uint16_t>(turned - static_cast<std::int32_t>(kHalfTurn)));
    }
  }

  void hop() {
    setSpeed(static_cast<std::int16_t>(speed() + kHopDrag));
    if (speed() >= 0) {
      setSpeed(0);
    }
    call(kVelocityIntegrate, tomba_, 1u);
    call(kSnapToRun, tomba_);
    call(kAnimationStep, tomba_);
    std::int32_t fall = s16(kVelocityY) + kGravity;
    if (fall > kMaxFall) {
      fall = kMaxFall;
    }
    setU16(kVelocityY, static_cast<std::uint32_t>(fall));
    setY(y() + fall * 0x100);
    call(kFloorStep, tomba_, 0u);
    if (s16(kVelocityY) <= 0) {
      return;
    }
    if (u8(kPhase) == 0) {
      setU8(kApexLatch, 1);
      setU8(kPhase, 1);
    }
    call(kGroundCheck, tomba_);
    if (u8(kLanded) == 0) {
      return;
    }
    call(kLandStep, tomba_);
    if (u8(kApexLatch) < 2u) {
      setU8(kApexLatch, 0);
    }
    stepSubstate();
    call(kStopFacing, tomba_);
    call(kSetAnimation, tomba_, kLandPose, 4u);
  }

  void land() {
    if (result(kAnimationStep, tomba_) == 2u) {
      return;
    }
    setU8(kSurfaceMode, 0);
    setU8(kMode, 0);
    endMode();
  }

  void slowDown() {
    call(kVelocityIntegrate, tomba_, 0u);
    call(kSnapToRun, tomba_);
    call(kAnimationStep, tomba_);
    sink();
    call(kGroundCheck, tomba_);
    const std::int32_t magnitude = std::max(std::abs(speed()) - kStopDrag, 0);
    setSpeed(speed() < 0 ? -magnitude : magnitude);
    if (speed() > kStopMaxSpeed) {
      setSpeed(kStopMaxSpeed);
    } else if (speed() < -kStopMaxSpeed) {
      setSpeed(-kStopMaxSpeed);
    }
    call(kDropStep, tomba_, 0u);
    if (u8(kLanded) == 0) {
      return;
    }
    if (result(kJumpPressed) != 0u) {
      setU8(kSurfaceMode, 0);
      jumpOff();
      return;
    }
    if (std::abs(speed()) >= kStopBelow) {
      return;
    }
    if (result(kSurfaceModeStep, tomba_) != 0u) {
      setU8(kSubstate, 1);
      return;
    }
    setU8(kSurfaceMode, 0);
    setU8(kMode, 0);
    endMode();
    call(kStopFacing, tomba_);
  }

  void jumpOff() {
    setU8(kMode, kAirMode);
    endMode();
  }

  std::int32_t y() const {
    return static_cast<std::int32_t>(core_.mem_r32(tomba_ + kY));
  }
  void setY(std::int32_t value) {
    core_.mem_w32(tomba_ + kY, static_cast<std::uint32_t>(value));
  }
};

} // namespace

void SlopeSlide::dispatch(Core *core) {
  const std::uint32_t tomba = core->r[4];
  const std::uint8_t area = core->mem_r8(AreaEntries::kCurrentArea);
  if (core->mem_r8(tomba + kMode) == kSlideMode && area != kSlideArea && area != kSlideArea2) {
    Slide(*core).run();
    return;
  }
  psx::cpu::callOriginalToReturn(*core, kModeDispatch, psx::cpu::ExecutionBudget::currentTurn(*core), __func__);
}

void SlopeSlide::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kModeDispatch, "SlopeSlide::dispatch", &SlopeSlide::dispatch);
}

} // namespace tomba

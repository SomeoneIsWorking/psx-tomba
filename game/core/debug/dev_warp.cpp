#include "debug/dev_warp.h"

#include "ai/boss_fight.h"
#include "core.h"
#include "core/engine/task_sm.h"
#include "debug/dev_gate.h"
#include "engine_types.h"
#include "frame/frame_cut.h"
#include "scene/field_transition.h"

#include <lucent/log.h>

namespace tomba {

namespace {

// Field machine states (TaskSm: top, sub-mode, area machine, sub-state).
constexpr uint16_t kRunningTop = 2;
constexpr uint16_t kIntroSubMode = 0;
constexpr uint16_t kFieldSubMode = 1;
// Area machines (sm[0x4c]): 2 is the field run, 3 the mid-transition run, 4..6 the GAME-image area handlers.
constexpr uint16_t kFieldRunMachine = 2;
// Machine 4 (G:80107230; areas 2, 7 and 20) also runs the field at sub-state 3 (G:80107444), between its area's
// enter (case 2) and leave (case 4) hooks; it takes the pending byte there as at 1.
constexpr uint16_t kHookedRunMachine = 4;
constexpr uint16_t kHookedRunning = 3;
constexpr uint16_t kExitCodeMachine = 5; // machines 5 and 6 leave on DevWarp::kHandlerExitRequest
constexpr uint16_t kLastAreaMachine = 6;
constexpr uint16_t kFieldRunning = 1;
constexpr uint16_t kOpeningScript = 9;
constexpr uint16_t kAreaChange = 6;
constexpr uint16_t kGameOver = 2;

// The door of the room Tomba is in, waiting for him to leave (FUN_80073328 case 3).
bool doorAwaitsRelease(Core &core, uint8_t key) {
  for (const uint32_t head : {T2_OBJLIST_HEAD_1, T2_OBJLIST_HEAD_2}) {
    for (uint32_t node = core.mem_r32(head); node != 0u; node = core.mem_r32(node + 0x24u)) {
      if (core.mem_r8(node + 3u) == key && core.mem_r8(node + 6u) == DevWarp::kDoorAwaitsRelease) {
        return true;
      }
    }
  }
  return false;
}

} // namespace

DevWarp::Phase DevWarp::phase(Core &core) {
  if (!DevGate::inGameStage(core)) {
    return Phase::Unavailable;
  }
  const TaskSm sm(&core);
  if (sm.top() != kRunningTop) {
    return Phase::Unavailable;
  }
  const bool opening = core.mem_r8(kLoadMode) == kScriptedOpening;
  const bool fieldMachine = sm.subMode() == kFieldSubMode && sm.stage4c() == kFieldRunMachine;
  if (opening && (sm.subMode() == kIntroSubMode || (fieldMachine && sm.s4e() == kOpeningScript))) {
    return Phase::Opening;
  }
  const bool running =
      sm.subMode() == kFieldSubMode && sm.stage4c() >= kFieldRunMachine && sm.stage4c() <= kLastAreaMachine;
  const bool fieldRunning =
      sm.s4e() == kFieldRunning || (sm.stage4c() == kHookedRunMachine && sm.s4e() == kHookedRunning);
  if (!opening && running && fieldRunning) {
    return Phase::Running;
  }
  return Phase::Unavailable;
}

std::string DevWarp::arm(Core &core, Destination destination) {
  const uint32_t area = destination.area;
  const uint32_t entry = destination.entry;
  const uint32_t entries = AreaEntries::count(core, area);
  if (entries == 0u) {
    return lucent::format("refused: area {} has no entries", area);
  }
  if (entry >= entries) {
    return lucent::format("refused: area {} has entries 0-{}", area, entries - 1u);
  }
  area_ = area;
  entry_ = entry;
  armed_ = true;
  transition_.reset();
  ending_ = false;
  gameOver_ = false;
  spot_.reset();
  room_.reset();
  return lucent::format("ok: warp armed for area {} entry {}", area_, entry_);
}

std::string DevWarp::armThrough(Core &core, Destination destination, uint8_t type) {
  if (type > kLastTransition) {
    return lucent::format("refused: transition types are 0-{}", kLastTransition);
  }
  // Only an arena's clear step requests type 8; its card picture is the arena's (texture group area + 0x1A).
  const uint32_t area = core.mem_r8(FrameCut::kAreaByte);
  if (type == kBossClearTransition &&
      (area < BossFight::kFirstArenaArea || area >= BossFight::kFirstArenaArea + BossFight::kFightCount)) {
    return lucent::format("refused: transition {} leaves a boss arena (areas {}-{}), not area {}",
                          type,
                          BossFight::kFirstArenaArea,
                          BossFight::kFirstArenaArea + BossFight::kFightCount - 1u,
                          area);
  }
  std::string reply = arm(core, destination);
  if (armed_) {
    transition_ = type;
    reply += lucent::format(" through transition {}", type);
  }
  return reply;
}

std::string DevWarp::armAt(Core &core, Destination destination, Spot spot) {
  std::string reply = arm(core, destination);
  if (armed_) {
    spot_ = spot;
    reply += lucent::format(" at sector {} ({}, {}, {})", spot.sector, spot.x, spot.y, spot.z);
  }
  return reply;
}

std::string DevWarp::armEnding() {
  armed_ = true;
  transition_.reset();
  ending_ = true;
  gameOver_ = false;
  spot_.reset();
  room_.reset();
  return "ok: ending armed";
}

std::string DevWarp::armGameOver() {
  armed_ = true;
  transition_.reset();
  ending_ = false;
  gameOver_ = true;
  spot_.reset();
  room_.reset();
  return "ok: game over armed";
}

std::string DevWarp::armRoom(Core &core, uint8_t key) {
  if (phase(core) != Phase::Running) {
    return "refused: the field is not running";
  }
  armed_ = true;
  transition_.reset();
  ending_ = false;
  gameOver_ = false;
  spot_.reset();
  room_ = key;
  return lucent::format("ok: room {} armed", key);
}

void DevWarp::applyArmed(Core &core, uint32_t frame) {
  if (!armed_) {
    return;
  }
  armed_ = false;
  const std::optional<uint8_t> room = room_;
  room_.reset();
  if (room) {
    if (phase(core) != Phase::Running) {
      lucent::error("warp", "room {} dropped at f{}: the field is not running", *room, frame);
      return;
    }
    const uint8_t swap = core.mem_r8(kRoomPhase);
    if (swap == kInRoom && core.mem_r8(kRoomKey) == *room && doorAwaitsRelease(core, *room)) {
      core.mem_w8(kRoomPhase, kSwapRelease);
      lucent::info("warp", "room {} left at f{}", *room, frame);
      return;
    }
    if (swap != 0) {
      lucent::error("warp", "room {} dropped at f{}: swap phase {} is under way", *room, frame, swap);
      return;
    }
    core.mem_w8(kRoomKey, *room);
    core.mem_w8(kRoomPhase, kSwapRequest);
    lucent::info("warp", "room {} requested at f{}", *room, frame);
    return;
  }
  const Phase now = phase(core);
  if (now == Phase::Unavailable) {
    lucent::error("warp", "area {} entry {} dropped at f{}: the field is no longer running", area_, entry_, frame);
    return;
  }
  if (gameOver_) {
    if (now != Phase::Running || TaskSm(&core).stage4c() != kFieldRunMachine) {
      lucent::error("warp", "game over dropped at f{}: the field run is not the running machine", frame);
      return;
    }
    TaskSm(&core).setS4e(kGameOver);
    lucent::info("warp", "game over requested at f{}", frame);
    return;
  }
  if (ending_) {
    if (now != Phase::Running || TaskSm(&core).stage4c() != kFieldRunMachine) {
      lucent::error("warp", "ending dropped at f{}: the field run is not the running machine", frame);
      return;
    }
    core.mem_w8(kPendingTransition, kEndingRequest);
    lucent::info("warp", "ending requested at f{}", frame);
    return;
  }
  if (now == Phase::Opening) {
    TaskSm sm(&core);
    core.mem_w8(kLoadMode, kOrdinaryPlay);
    core.mem_w8(kTransitionType, kDoorTransition);
    sm.setSubMode(kFieldSubMode);
    sm.setStage4c(kFieldRunMachine);
    sm.setS4e(kAreaChange);
  }
  if (transition_) {
    core.mem_w8(kTransitionType, *transition_);
    if (*transition_ == kDoorTransition && now == Phase::Running) {
      core.mem_w8(kFadeRequest, kFadeOut);
    }
    if (*transition_ == kBossClearTransition) {
      core.mem_w16(FieldTransition::kClearedArena, core.mem_r8(FrameCut::kAreaByte));
    }
  }
  if (spot_) {
    const auto fixed = [](int16_t v) {
      return static_cast<uint32_t>(static_cast<uint16_t>(v)) << 16;
    };
    core.mem_w32(kSavedPosition, fixed(spot_->x));
    core.mem_w32(kSavedPosition + 4u, fixed(spot_->y));
    core.mem_w32(kSavedPosition + 8u, fixed(spot_->z));
    core.mem_w8(kSavedSector, spot_->sector);
    core.mem_w8(kSpawnAtSaved, 1);
  }
  if (area_ != 0u && core.mem_r8(FrameCut::kAreaByte) == 0u && core.mem_r8(kPigBasketQuest) == kBasketCarried) {
    core.mem_w8(kPigBasketQuest, kBasketAtRest);
    lucent::info("warp", "pig basket set down in A00 for the warp to area {}", area_);
  }
  core.mem_w16(kDestination, static_cast<uint16_t>((area_ << 8) | entry_));
  const bool exitCode = TaskSm(&core).stage4c() >= kExitCodeMachine;
  core.mem_w8(kPendingTransition, exitCode ? kHandlerExitRequest : kDoorRequest);
  lucent::info("warp", "area {} entry {} requested at f{}", area_, entry_, frame);
}

} // namespace tomba

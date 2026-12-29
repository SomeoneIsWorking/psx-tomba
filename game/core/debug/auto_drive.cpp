#include "debug/auto_drive.h"

#include "core.h"
#include "core/engine/task_sm.h"
#include "debug/dev_warp.h"
#include "entry/session.h"
#include "game.h"
#include "sched/task_slot_layout.h"

#include <lucent/log.h>

namespace tomba {
namespace {

constexpr const char *kScreenNames[] = {"boot", "front end", "scripted opening", "free roam"};

} // namespace

AutoDrive::Screen AutoDrive::screenOf(Core &core) {
  const uint32_t task0 = sched::taskSlotBase(0);
  const uint32_t stage = core.mem_r32(task0 + sched::kTaskEntry);
  if (stage == sched::kStageDemoEntry) {
    return Screen::FrontEnd;
  }
  if (stage == sched::kStageGameEntry) {
    return core.mem_r8(DevWarp::kLoadMode) == DevWarp::kOrdinaryPlay ? Screen::FreeRoam : Screen::ScriptedOpening;
  }
  return Screen::Boot;
}

void AutoDrive::beforeFrame(Core &core, uint32_t frame) {
  if (!armed_) {
    armed_ = true;
    done_ = !sessionOf(&core).settings.autoSkip;
    if (!done_) {
      lucent::info("autoskip", "armed: drive into GAME free-roam");
    }
  }
  // A picker's preview panel stays on its title.
  if (done_ || !core.game->pad.holdsPlayerInput()) {
    return;
  }
  const Screen screen = screenOf(core);
  if (screen != last_) {
    lucent::info("autoskip", "{} at frame {}", kScreenNames[static_cast<int>(screen)], frame);
    last_ = screen;
  }
  Engine &engine = eng(&core);
  switch (screen) {
  case Screen::Boot:
    return;
  case Screen::FrontEnd:
    if (engine.demo.menuWaits()) {
      engine.demo.startNewGame();
    }
    return;
  case Screen::ScriptedOpening:
    if (engine.openingRuns()) {
      engine.skipOpening();
    } else if (TaskSm(&core).subMode() == 0 && engine.sop.narrationRuns()) {
      engine.sop.skipNarration();
    }
    return;
  case Screen::FreeRoam:
    done_ = true;
    return;
  }
}

} // namespace tomba

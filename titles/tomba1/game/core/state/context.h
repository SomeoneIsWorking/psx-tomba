// The one per-Core owner of Tomba! 1's native subsystem state.
#pragma once

#include "area_autosave.h"
#include "area_model_ends.h"
#include "dev_camera_limit.h"
#include "dev_life_loss.h"
#include "dev_warp.h"
#include "game_runtime.h"
#include "guest_task_slots.h"
#include "pad_mode.h"
#include "room_view.h"
#include "screen_skip.h"
#include "title_continue.h"
#include "title_state.h"

class Core;

namespace tomba1 {

// Created with each Game (Runtime::createSession); every per-game native owner lives here.
class Context final : public psx::game::TitleSessionState {
public:
  explicit Context(Core &core);

  GuestTaskSlots tasks;
  PadMode padMode;
  DevWarp warp;
  DevCameraLimit cameraLimit;
  DevLifeLoss lifeLoss;
  ScreenSkip screenSkip;
  TitleContinue titleContinue;
  AreaAutosave areaAutosave;
  AreaModelEnds areaModelEnds;
  RoomView roomView;
  TitleState titleState{tasks, areaAutosave, titleContinue};
};

Context &context(Core &core);
const Context &context(const Core &core);

} // namespace tomba1

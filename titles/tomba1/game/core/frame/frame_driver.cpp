#include "frame_driver.h"

#include "context.h"
#include "core.h"
#include "disc_loader.h"
#include "execution_control.h"
#include "execution_exit.h"
#include "game.h"
#include "game_options.h"
#include "guest_call.h"
#include "logic_frame.h"
#include "packet_pool.h"
#include "stream_field_turn.h"

#include <cstdlib>
#include <lucent/log.h>

namespace tomba1 {
namespace {

constexpr std::uint32_t kVblankEventClass = 0xF2000003u;
constexpr std::uint32_t kVblankEventSpec = 2u;
constexpr std::uint32_t kRequestedFields = 0x1F8001EAu;
constexpr std::uint32_t kDrawSyncBeforeVblank = 0x1F8001ECu;
constexpr std::uint32_t kDrawSync = 0x8005EB54u;
constexpr std::uint32_t kResetGraph = 0x8005E694u;
constexpr std::uint32_t kDisplaySwap = 0x80016940u;
constexpr std::uint32_t kTickTaskSleeps = 0x800173B0u;

} // namespace

FrameDriver::FrameDriver(Game &game) : game_(game) {}

void FrameDriver::finishMainIteration(Core &core, std::uint32_t fields) {
  if (core.mem_r16(kDrawSyncBeforeVblank) != 0u) {
    psx::cpu::callGuestNow(core, __func__, kDrawSync, 0u);
  }

  for (std::uint32_t field = 0; field < fields; ++field) {
    game_.hle.deliverEvent(kVblankEventClass, kVblankEventSpec);
    serviceStreamField(core);
  }

  if (core.mem_r16(kDrawSyncBeforeVblank) == 0u) {
    psx::cpu::callGuestNow(core, __func__, kResetGraph, 1u);
  }

  const std::uint8_t displayState = core.mem_r8(0x1F8001CCu);
  if ((displayState < 2u || displayState == 3u) && core.mem_r16(0x1F8001F0u) < 0x4001u) {
    if (displayState == 3u) {
      core.mem_w8(0x1F8001CCu, 2u);
    }
    psx::cpu::callGuestNow(core, __func__, kDisplaySwap);
    psx::cpu::callGuestNow(core, __func__, kTickTaskSleeps);
    DiscLoader::finishAfterFlip(core, context(core).tasks);
  }
}

void FrameDriver::stepFrame(Core &core, std::uint32_t frame) {
  if (core.game != &game_ || frame != completedFrames_ + 1u) {
    lucent::error("tomba1-frame",
                  "invalid frame request: game-bound={} requested={} completed={}",
                  core.game == &game_,
                  frame,
                  completedFrames_);
    std::abort();
  }

  game_.timing.frameTick();
  psx::frame::LogicFrame::begin(game_, frame);

  core.mem_w16(0x1F8001E8u, 0u);
  if (core.mem_r16(0x1F8001F0u) < 0x4001u) {
    const std::int16_t parity = static_cast<std::int16_t>(core.mem_r16(0x1F8001F4u));
    core.mem_w32(0x8009C8A8u, static_cast<std::uint32_t>(parity * 0x780 + 0x800A1890));
  }

  GameOptions::follow(core);
  context(core).warp.applyArmed(core, frame);
  context(core).lifeLoss.applyArmed(core, frame);
  context(core).cameraLimit.applyArmed(core);
  context(core).screenSkip.beforeTasks(core);
  context(core).titleContinue.beforeTasks(core);
  context(core).tasks.runScheduledTasks(core);
  context(core).areaAutosave.afterTasks(core);
  lucent::debug("tomba1-packet-pool",
                "frame {} pass holds {} of {} bytes",
                frame,
                PacketPool::passBytes(core),
                PacketPool::kPassBytes);

  const std::uint32_t fields = core.mem_r16(kRequestedFields);
  if (fields == 0u || fields > 4u) {
    lucent::error("tomba1-frame", "retail frame requested {} display fields; expected 1..4", fields);
    std::abort();
  }
  finishMainIteration(core, fields);
  game_.presentation.commit(&core, static_cast<int>(fields));
  ++completedFrames_;
}

} // namespace tomba1

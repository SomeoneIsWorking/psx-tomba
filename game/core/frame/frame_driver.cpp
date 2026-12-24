#include "frame/frame_driver.h"

#include "core.h"
#include "debug/dev_control.h"
#include "entry/runtime.h"
#include "entry/session.h"
#include "game.h"
#include "guest_call.h"
#include "hle/libapi_intr.h"
#include "render.h"
#include "render/guest_ordering_table.h"
#include "scene/cutscene_fast_forward.h"
#include "ui/game_options.h"
#include "world/sea_sector.h"

#include <array>
#include <cstdlib>
#include <lucent/log.h>
#include <optional>

namespace tomba {
namespace {

using tomba::render::OrderingTable;
using tomba::render::PacketPool;

// The events FUN_80050B08's pass delivers: root counter 2, VBlank and the CD.
constexpr std::array<uint32_t, 3> kFrameEvents{0xF2000003u, 0xF0000001u, 0xF0000009u};

uint8_t bufferParity(Core &core) {
  return core.mem_r8(kBufferParityAddress);
}

uint32_t currentEnv(Core &core) {
  return core.mem_r32(OrderingTable::kBasePointer);
}

void clearOrderingTable(Core &core, uint32_t env) {
  psx::cpu::callGuestNow(core, __func__, kClearOTagR, env, kOtEntries);
}

void putDispEnv(Core &core, uint32_t env) {
  psx::cpu::callGuestNow(core, __func__, kPutDispEnv, env + kDispEnvOffset);
}

// Flip the parity and point the env pointer at that buffer, as 0x80050C6C does.
uint32_t flipBuffer(Core &core) {
  const uint8_t parity = static_cast<uint8_t>(1u - bufferParity(core));
  core.mem_w8(kBufferParityAddress, parity);
  const uint32_t env = kDisplayBufferBase + parity * kDisplayBufferStride;
  core.mem_w32(OrderingTable::kBasePointer, env);
  return env;
}

// The pass top after the dwell reset. The guest draws each pass into its parity's pool while the GPU reads the
// other; finishPass draws the OT before the next pass, so every pass has both pools.
void rotatePacketPool(Core &core) {
  const uint32_t last = core.mem_r32(PacketPool::kCursor);
  if ((last | 0x80000000u) > PacketPool::kEnd) {
    lucent::error(
        "tomba-frame", "the pass ended its packets at {:08X}, past the pool end {:08X}", last, PacketPool::kEnd);
    std::abort();
  }
  lucent::debug("tomba-packet-pool",
                "pass holds {} of {} bytes",
                (last & 0xFFFFFFu) - (PacketPool::kBase & 0xFFFFFFu),
                PacketPool::kEnd - PacketPool::kBase);
  core.mem_w32(PacketPool::kLastCursor, last);
  core.mem_w32(PacketPool::kCursor, PacketPool::kBase & 0xffffffu);
  // The last pass's packets were drawn, so the places of their vertices are spent; a replay then logs none.
  core.vertexPlaces.forget(PacketPool::kBase, PacketPool::kEnd - PacketPool::kBase);
}

// An undrawn pass keeps the OT from the GPU: no present shows its picture.
void finishPass(Core &core, bool draws) {
  const uint32_t env = currentEnv(core);
  switch (static_cast<PresentState>(core.mem_r8(kPresentStateAddress))) {
  case PresentState::Present:
    putDispEnv(core, env);
    psx::cpu::callGuestNow(core, __func__, kPutDrawEnv, env + kDrawEnvOffset);
    if (draws) {
      eng(&core).drawOTag(FrameDriver::otHead(core));
    }
    clearOrderingTable(core, flipBuffer(core));
    return;
  case PresentState::Swap:
    putDispEnv(core, env);
    core.mem_w8(kPresentStateAddress, static_cast<uint8_t>(PresentState::Hold));
    flipBuffer(core);
    return;
  case PresentState::Clear:
    clearOrderingTable(core, env);
    return;
  case PresentState::Hold:
    return;
  }
}

} // namespace

FrameDriver::FrameDriver(Game &game) : game_(&game) {}

uint32_t FrameDriver::otHead(Core &core) {
  return currentEnv(core) + kOtHeadOffset;
}

bool FrameDriver::pastBootPrefix() const {
  return sessionOf(&game_->core).bootCards.finished();
}

void FrameDriver::enterLoop(Core &core) {
  // Engine::frameUpdate runs libsnd's VBlank handler FUN_800909C0 once per field.
  core.game->timing.titleRunsVBlankHandler();
  for (uint32_t buffer = 0; buffer < 2u; ++buffer) {
    const uint32_t base = kDisplayBufferBase + buffer * kDisplayBufferStride;
    core.otTables.name(kOtTable, base, kOtEntries, sizeof(uint32_t), psx::gpu::OtWalk::HighToLow);
  }
  const uint8_t parity = bufferParity(core);
  core.mem_w32(PacketPool::kCursor, PacketPool::kBase);
  const uint32_t env = kDisplayBufferBase + parity * kDisplayBufferStride;
  core.mem_w32(OrderingTable::kBasePointer, env);
  clearOrderingTable(core, env);
}

void FrameDriver::stepFrame(Core &core, uint32_t frame) {
  if (!core.game || core.game != game_) {
    lucent::error("tomba-frame", "FrameDriver used with a different or unbound Game");
    std::abort();
  }

  Game &game = *game_;
  Session &session = sessionOf(&core);
  if (!session.bootCards.finished()) {
    session.bootCards.step(core);
    return;
  }

  autoDrive_.beforeFrame(core, frame);
  // The first pass commits the last record. A pass shows the buffer the pass before drew, so the last two draw.
  const int passes = sessionOf(&core).cutsceneFastForward.passes(core);
  for (int pass = 0; pass < passes; ++pass) {
    runPass(core, frame, {.commits = pass == 0, .draws = pass + 2 >= passes, .audible = pass == 0});
  }
  if (passes > 1) {
    eng(&core).frameCut().notePassesSkipped();
  }
}

void FrameDriver::runPass(Core &core, uint32_t frame, PassRole role) {
  Game &game = *game_;
  Session &session = sessionOf(&core);
  game.timing.logicFrame = frame;
  game.perf.frameBegin();
  game.timing.frameTick();
  LibapiIntr::mirrorHostVblank(core, game.timing.vblank);
  // The engine's own frame-rate transaction opens here: zero the guest's dwell counter (what
  // FUN_80050b08 does at 0x80050C8C at the top of its pass) so the per-field work later in this
  // frame counts against this frame and not the last one. FrameCadence owns the decision; the
  // frame driver only sequences it. The one check that matters is at the bottom.
  eng(&core).cadence().beginLogicFrame();
  rotatePacketPool(core);
  for (uint32_t eventClass : kFrameEvents) {
    game.hle.deliverEvent(eventClass, 0xffffffffu);
  }

  game.pad.serviceFrame();
  session.cd.audioTrace("pre");
  game.perf.markPre();

  // The last pass's movie step (StrMovie) presented its own frame; the fields it covered are this frame's.
  const std::optional<int> movieFields = game.fmv.takeStepFields();
  if (movieFields && game.fmv.presenting() && game.fmv.framesPlayed() == 1) {
    lucent::info("tomba-movie", "movie began: guest VBlank callbacks {}", eng(&core).cadence().vblanksSpent());
  }
  // The pending capture is consumed before any producer begins this frame. Engine::frameUpdate owns
  // Tomba's pad-edge and per-VBlank audio work; this driver owns the one presentation fence.
  eng(&core).frameUpdate(role.audible, movieFields.value_or(eng(&core).cadence().vblanksPerLogicFrame()));
  game.perf.phaseBegin(GpuPerf::Phase::Present);
  if (movieFields) {
    game.presentation.commitUnpresented(core, *movieFields);
    if (!game.fmv.presenting()) {
      lucent::info("tomba-movie",
                   "movie fields delivered: guest field {}, guest VBlank callbacks {}",
                   game.timing.displayField(),
                   eng(&core).cadence().vblanksSpent());
    }
  } else if (role.commits) {
    game.presentation.commit(&core, FrameCadence::kRetailVblanksPerLogicFrame);
  }
  session.cropLayers.beginPass();
  // Packet spans live as long as the record: the OT walked last pass is sealed by this commit.
  core.rsub.otAttr.beginLogicFrame(frame);
  game.perf.phaseEnd(GpuPerf::Phase::Present);

  devControl_.applyArmed(core, frame);
  GameOptions::sync(core);
  SeaSector::sync(core);
  session.waterSurface.sync(core);
  session.cd.audioTrace("post");
  game.perf.phaseBegin(GpuPerf::Phase::GameLogic);
  session.scheduler.step();
  game.perf.phaseEnd(GpuPerf::Phase::GameLogic);

  eng(&core).musicCoord.tick();
  session.cd.audioTrace("coord");
  psx::cpu::callGuestNow(core, __func__, kStockLibgpu.drawSync, 0);
  session.scheduler.tickSleepCountdown();
  finishPass(core, role.draws);
  eng(&core).frameCut().notePassEnded(core);
  session.drawReplay.endFrame(eng(&core).frameCut());
  game.perf.frameEnd();
  // Close the frame's cadence transaction, once per frame, with the counts named. This reports on
  // the GUEST's own mechanism, not on the port's: the guest's vsync callback (LAB_800506B4) is what
  // advances the dwell counter, and a frame that ends with it short of the quota means the engine's
  // gate would still be shut. Saying so every frame is the point — a cadence that drifts silently
  // is the defect FrameCadence exists to prevent.
  eng(&core).cadence().endLogicFrame(frame);
  diagnostics_.afterFrame(core, frame);
}

} // namespace tomba

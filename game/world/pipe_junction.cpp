// game/world/pipe_junction.cpp — PipeJunction, see pipe_junction.h.
#include "world/pipe_junction.h"

#include "core.h"
#include "execution_exit.h"
#include "frame/frame_cut.h"
#include "native_dispatch.h"
#include "overrides/native_override_catalog.h"

#include <cstdint>

namespace tomba {
namespace {

constexpr std::uint32_t kBranch = 0x80047B5Cu;
constexpr std::uint32_t kJunctionTag = 0x1F8001A8u;
constexpr std::uint8_t kMine = 1u;
constexpr std::uint8_t kPipeSector = 4u;
constexpr std::uint32_t kSector = 0x2Au;
constexpr std::uint32_t kY = 0x32u;
// How mode 0xA takes the side 0 branch, bits 4..7 of Tomba's copy of the tag: 8 climbs there, 0 hops down.
constexpr std::uint32_t kTagCopy = 0x16Cu;
constexpr std::uint32_t kSideMove = 0xF0u;
// A height inside the far side's link window, (-6724, -5024] here with the test's own offset of 128.
constexpr std::int16_t kLowerPipeY = -6272;
constexpr std::int16_t kPipeTopY = -6900;  // above this Tomba is on the crossing pipe
constexpr std::uint32_t kTurnsAlone = 8u;  // the side 0 branch taken with no input
constexpr std::uint32_t kTakenByPush = 4u; // the side 0 branch taken by holding up

void runOriginal(Core &core) {
  psx::cpu::callOriginalToReturn(core, kBranch, psx::cpu::ExecutionBudget::currentTurn(core), "PipeJunction::branch");
}

} // namespace

void PipeJunction::branch(Core *core) {
  const std::uint32_t node = core->r[4];
  const std::uint32_t tag = core->mem_r16(kJunctionTag);
  const std::int32_t y = core->mem_r16s(node + kY);
  if (core->r[5] != 0 || core->mem_r8(FrameCut::kAreaByte) != kMine || core->mem_r8(node + kSector) != kPipeSector ||
      (tag & kTurnsAlone) == 0 || y >= kPipeTopY) {
    runOriginal(*core);
    return;
  }
  core->mem_w16(node + kY, static_cast<std::uint16_t>(kLowerPipeY));
  runOriginal(*core);
  core->mem_w16(node + kY, static_cast<std::uint16_t>(y));
  core->mem_w16(kJunctionTag, static_cast<std::uint16_t>((tag & ~kTurnsAlone) | kTakenByPush));
  core->mem_w8(node + kTagCopy, static_cast<std::uint8_t>(core->mem_r8(node + kTagCopy) & ~kSideMove));
}

void PipeJunction::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kBranch, "PipeJunction::branch", &PipeJunction::branch);
}

} // namespace tomba

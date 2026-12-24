#include "title_state.h"

#include "area_autosave.h"
#include "blob_codec.h"
#include "core.h"
#include "dev_warp.h"
#include "title_continue.h"
#include "tomba1/game/core/entry/overlay_natives.h"

namespace tomba1 {

bool TitleState::inField(Core &core) {
  return DevWarp::fieldRunning(core);
}

bool TitleState::save(psx::platform::BlobWriter &out, std::string &) const {
  out.boolean(autosave_.transiting());
  for (const GuestTaskSlots::TaskSlot &slot : tasks_.slots()) {
    for (const std::uint32_t reg : slot.context.r) {
      out.u32(reg);
    }
    out.u32(slot.context.hi);
    out.u32(slot.context.lo);
    out.u32(slot.context.pc);
    out.u32(slot.entry);
    out.u32(slot.resumeAddress);
    out.u32(slot.budgetResumes);
    out.boolean(slot.contextReady);
  }
  return true;
}

bool TitleState::load(psx::platform::BlobReader &in, std::string &error) {
  stagedTransit_ = in.boolean();
  for (GuestTaskSlots::TaskSlot &slot : stagedSlots_) {
    slot = {};
    for (std::uint32_t &reg : slot.context.r) {
      reg = in.u32();
    }
    slot.context.hi = in.u32();
    slot.context.lo = in.u32();
    slot.context.pc = in.u32();
    slot.entry = in.u32();
    slot.resumeAddress = in.u32();
    slot.budgetResumes = in.u32();
    slot.contextReady = in.boolean();
  }
  if (!in.ok()) {
    error = "tomba1.tasks: the task slots are truncated";
    return false;
  }
  return true;
}

void TitleState::restored(Core &core) {
  tasks_.adopt(stagedSlots_);
  autosave_.resume(stagedTransit_);
  titleContinue_.forget();
  OverlayNatives::adoptRestored(core);
}

} // namespace tomba1

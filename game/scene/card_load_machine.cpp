#include "card_load_machine.h"

#include "card_browser.h"
#include "card_pages.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "game.h"
#include "guest_call.h"

namespace tomba::scene {

namespace {

inline constexpr std::uint32_t kMachineState = 0x800bf84au; // DAT_800bf84a: the sub-machine's state byte
inline constexpr std::uint32_t kLoadDone = 0x1f80019bu;     // set once the AREA-slot read completed
inline constexpr std::uint32_t kPageFlag137 = 0x1f800137u;  // ==1: state-index re-select suppressed
inline constexpr std::uint32_t kStateIndex = 0x1f80023bu;   // published area state index
inline constexpr std::uint32_t kCrdFile = 1u;
inline constexpr std::uint32_t kLoadPageIndex = 0x0cu;

// FUN_800750D8(idx, 1) after the page opens/closes: the DEMO page always selects the load page's
// index; the in-game pages re-select the area's own index unless 0x1F800137 suppresses it.
void reselectStateIndex(Core &c, std::uint32_t inGame) {
  if (inGame == 0u) {
    eng(&c).audioDispatch.dispatch3Way(kLoadPageIndex, 1u);
    return;
  }
  if (c.mem_r8(kPageFlag137) == 1u) {
    return;
  }
  eng(&c).audioDispatch.dispatch3Way(c.mem_r8(kStateIndex), 1u);
}

} // namespace

void loadCardCode(Core &core) {
  sessionOf(&core).nativeOverrides.loadAreaSlotFile(core, eng(&core).activeAreaOverlay, kCrdFile);
  core.mem_w8(kLoadDone, 1); // case 3 reads this
}

void restoreAreaSlot(Core &core) {
  Core *c = &core;
  constexpr std::uint32_t kAreaSlot = 0x8018A000u;
  constexpr std::uint32_t kDiscBase = 0x800BE100u;   // the area DATA's sector base
  constexpr std::uint32_t kAreaSector = 0x800A3EC8u; // the loaded area DATA's sector, from kDiscBase
  constexpr std::uint32_t kFileSizes = 0x800BE11Cu;  // + file * 8
  constexpr std::uint32_t kRead = 0x8001DC40u;
  sessionOf(c).nativeOverrides.retireOverlay(*c, eng(c).activeAreaOverlay);
  psx::cpu::callGuestNow(*c,
                         __func__,
                         kRead,
                         kAreaSlot,
                         c->mem_r32(kDiscBase) + c->mem_r32(kAreaSector),
                         c->mem_r32(kFileSizes + (kCrdFile * 8u)));
}

bool replayCardPage(Core &core, std::uint32_t pageMode) {
  if (!sessionOf(&core).drawReplay.frame().replaying()) {
    return false;
  }
  const std::uint8_t state = core.mem_r8(kMachineState);
  if (state == 1u || state == 4u) {
    psx::cpu::callGuestNow(core, __func__, card::kCardMenuStep, pageMode);
  }
  return true;
}

void stepCardLoadMachine(Core &core, const StepCardLoadMachineArgs &args) {
  auto [mode, inGame] = args;
  const std::uint32_t pageMode = inGame == 0u ? mode | CardPages::kFromTitle : mode;
  if (replayCardPage(core, pageMode)) {
    return;
  }
  Core *c = &core;
  const std::uint8_t state = c->mem_r8(kMachineState);
  switch (state) {
  case 0: {
    psx::cpu::callGuestNow(*c, __func__, 0x8001cf2cu); // engine update
    loadCardCode(*c);
    c->mem_w8(kMachineState, 1);
    reselectStateIndex(*c, inGame);
    break;
  }
  case 1:
    psx::cpu::callGuestNow(*c, __func__, 0x8007be18u, pageMode); // overlay slot browser
    if (c->mem_r16(c->mem_r32(kStatePtr) + 0x50) < 2u) {
      break;
    }
    if (inGame == 0u) {
      c->mem_w8(kMachineState, 3);
      break;
    }
    c->mem_w8(kMachineState, 2);
    psx::cpu::callGuestNow(*c, __func__, 0x8001cf2cu); // engine update
    break;
  case 2:
    // In-game only: FUN_80045580(1) (assetReady) starts the spawned reload of the area's DAT
    // payload over the AREA slot, which overwrites the CRD overlay's code, so its image retires
    // first. The guest never restores an OPN image here either (asset.cpp's 0x800BF89C==2 path).
    sessionOf(c).nativeOverrides.retireOverlay(*c, eng(c).activeAreaOverlay);
    psx::cpu::callGuestNow(*c, __func__, 0x80045580u, kCrdFile);
    if (c->r[2] != 0u) {
      c->mem_w8(kMachineState, 3);
    }
    break;
  case 3:
    if (c->mem_r8(kLoadDone) != 0u) {
      c->mem_w8(kMachineState, 4);
    }
    break;
  case 4: {
    psx::cpu::callGuestNow(*c, __func__, 0x8007be18u, pageMode); // run the chosen action (sets sm[0x6b])
    const bool loadAccepted = mode == 0u && c->mem_r8(c->mem_r32(kStatePtr) + 0x6b) == 7u;
    if (!loadAccepted && inGame == 1u) {
      reselectStateIndex(*c, inGame);
    }
    c->mem_w8(kMachineState, 0);
    break;
  }
  default:
    c->mem_w8(kMachineState, 0);
    break;
  }
}

} // namespace tomba::scene

#pragma once

#include <cstdint>

class Core;

namespace tomba::scene {

inline constexpr std::uint32_t kStatePtr = 0x1f800138u;

struct StepCardLoadMachineArgs {
  std::uint32_t mode;
  std::uint32_t inGame;
};
// Advance the memory-card LOAD/SAVE page sub-machine, guest FUN_8007BF20(mode, inGame), one step.
// mode is the browser mode handed to the resident UI driver FUN_8007BE18 (0 = load page,
// 0x81 = save page); inGame selects the caller: 0 for the DEMO title-screen load page, 1 for the
// pause-menu pages, which additionally reload the area's DAT payload over the card overlay's slot
// (states 2/3) and re-select the area's state index afterwards.
//
// Native+SYNC because case 0's disc read (FUN_80045558(1) = FUN_8001DC40 to 0x8018A000) would
// spin forever in the no-IRQ runtime. This is also the one owner of CRD code-image residency in the
// AREA slot: the overlay is activated right after its synchronous load and retired before the
// in-game area-asset reload overwrites it.
void stepCardLoadMachine(Core &core, const StepCardLoadMachineArgs &args);

// While the page is replayed for an in-between: runs only the machine's drawing, the browser step of states 1 and 4,
// and returns true. The reads, the sound and the state changes are the frame's, and their BIOS and SPU calls cannot be
// put back.
bool replayCardPage(Core &core, std::uint32_t pageMode);

// FUN_80045558(1): CRD into the AREA slot, synchronously, and marked loaded.
void loadCardCode(Core &core);
// The area DATA under CRD read back, synchronously: FUN_80045580(1)'s read of CRD's length from the area DATA's sector.
void restoreAreaSlot(Core &core);

} // namespace tomba::scene

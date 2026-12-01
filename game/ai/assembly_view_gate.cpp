// game/ai/assembly_view_gate.cpp — FUN_80130AC4 (A00), tomba2-decomp docs/notes/sector-visibility-gates.md.
#include "assembly_view_gate.h"

#include "assembly_node.h"
#include "core.h"
#include "guest_abi.h"
#include "guest_call.h"

namespace tomba {

namespace {

constexpr uint32_t kTombaSector = 0x800E7EAAu;
constexpr uint32_t kCullAtOffset = 0x80077A4Cu; // Cull::cullWrapperOffsetFlag1
constexpr uint32_t kPartPos = 0x2Cu;            // three s16 at a 4-byte stride
constexpr uint32_t kOffsets = 0x10u;            // sp-relative, 8 bytes per tested part
constexpr uint32_t kFixedConfig = 0x1u;
constexpr uint32_t kThreeParts = 0x2u;
constexpr GuestFrameSpill kSpills[2] = {{16, 0x28}, {31 /*ra*/, 0x2C}};

uint32_t offsetSlot(const Core &core, int first, int part) {
  return core.r[psx::cpu::kSp] + kOffsets + static_cast<uint32_t>(part - first) * 8u;
}

// Stores each part's offset from part 0, then culls them in order; the first kept part shows the node.
uint32_t cullParts(Core &core, uint32_t node, int first, int last) {
  const AssemblyNode assembly(&core, node);
  for (int part = first; part <= last; part++) {
    const uint32_t slot = offsetSlot(core, first, part);
    for (uint32_t axis = 0; axis < 3; axis++) {
      const uint32_t field = kPartPos + axis * 4u;
      core.mem_w16(slot + axis * 2u,
                   static_cast<uint16_t>(core.mem_r16(assembly.childPtr(part) + field) -
                                         core.mem_r16(assembly.childPtr(0) + field)));
    }
  }
  for (int part = first; part <= last; part++) {
    const uint32_t slot = offsetSlot(core, first, part);
    const auto offset = [&core, slot](uint32_t axis) {
      return static_cast<uint32_t>(static_cast<int32_t>(core.mem_r16s(slot + axis * 2u)));
    };
    if (psx::cpu::callGuestNowResult(core, "AssemblyViewGate", kCullAtOffset, node, offset(0), offset(1), offset(2)) !=
        0u) {
      return 1u;
    }
  }
  return 0u;
}

} // namespace

uint32_t AssemblyViewGate::visible(Core &core, uint32_t node) {
  GuestFrame<0x30, 2> frame(&core, kSpills);
  core.r[16] = node;
  const uint32_t config = AssemblyNode(&core, node).configWord();
  const uint32_t sector = core.mem_r8(kTombaSector);
  if ((config & kFixedConfig) == 0u) {
    if (sector - 19u < 5u) {
      return 1u;
    }
    // Retail hides it outside sectors 14-27.
    return cullParts(core, node, 2, 2);
  }
  // Retail hides it from sector 12 on, and the two-part form in sector 1 unless the view mode is 2.
  if ((config & kThreeParts) != 0u) {
    return cullParts(core, node, 1, 3);
  }
  return cullParts(core, node, 1, 2);
}

} // namespace tomba

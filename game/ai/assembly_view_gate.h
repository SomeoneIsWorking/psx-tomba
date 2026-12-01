// game/ai/assembly_view_gate.h — FUN_80130AC4, whether an assembly (FUN_8012EB54) shows this frame.
#pragma once
#include <cstdint>

struct Core;

namespace tomba {

// Retail hides the assembly whenever Tomba stands outside its sectors; here those sectors run the gate's own
// part culls instead, so an assembly in view and within the draw distance shows (issue 0084).
class AssemblyViewGate {
public:
  // a0 = assembly node; returns v0 (1 = shown), leaving the guest frame's stores as the guest does.
  static uint32_t visible(Core &core, uint32_t node);
};

} // namespace tomba

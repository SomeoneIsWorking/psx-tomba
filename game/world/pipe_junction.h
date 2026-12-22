// game/world/pipe_junction.h — the mine pipe's junction above the crossing pipe, open to both sides (plan 0167).
#pragma once

class Core;

namespace tomba {
namespace native {
class NativeOverrideCatalog;
} // namespace native

class PipeJunction {
public:
  // Collision_junctionBranch 0x80047B5C (a0 node, a1 side; v0 1 with the branch's headings in 0x1F8001A0/1A2, else 0
  // with the side's bits cleared from the junction tag 0x1F8001A8). A01's sector 4 crosses over the pipe of sectors 14
  // and 15. From its top the links let Tomba jump down only toward the viewer (sector 14); the far side's (sector 15)
  // opens from the lower pipe up to y -6692, as the turn with no input. Here it opens from the top too, as a hop
  // down when up is held, the way down is held on the near side.
  static void branch(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba

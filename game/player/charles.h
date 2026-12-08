// game/player/charles.h — Charles on controller 2 (plan 0064, ModSettings::charlesCoop).
//
// Charles is an ordinary pool node with his own model and the game's actor routines (tomba2-decomp
// docs/notes/charles.md): his A02 handler FUN_8011C52C binds 15 render records from his model
// (TOMBA2.DAT entry 11) and A02's record template, points his animation at the resident human
// sequence table, and each frame enqueues, steps and transforms the node. This owner spawns the same
// node in any area, keeps his model and template in the title data window (Core::mapTitleData) since
// no area keeps them resident, and steers him from the second pad where his scripts would.
#pragma once

#include <cstdint>

struct Core;

namespace tomba::player {

class Charles {
public:
  // The node's handler: the title data window holds no code, so no guest jump reaches this key.
  static constexpr std::uint32_t kHandler = 0x9F000000u;

  // Engine::fieldFrame, before the object walk: drop-in and drop-out on controller 2's Start, and the node
  // spawned or removed to match.
  void frame(Core &core);
  // The node's per-frame handler (BehaviorDispatch), with the node in a0.
  void tick(Core &core, std::uint32_t node);

private:
  void fillWindow(Core &core);
  std::uint32_t findNode(Core &core) const;
  void spawn(Core &core);
  void init(Core &core, std::uint32_t node);
  void steer(Core &core, std::uint32_t node);

  bool joined_ = false;
  std::uint16_t held_ = 0;     // controller 2's buttons this frame, active-high
  std::uint16_t jumpHeld_ = 0; // the buttons his last step saw, for Cross's edge
  std::uint32_t templateOffset_ = 0;
};

} // namespace tomba::player

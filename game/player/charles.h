// game/player/charles.h — Charles on controller 2 (plan 0064, ModSettings::charlesCoop).
//
// Charles is an ordinary pool node with his own model and the game's actor routines (tomba2-decomp
// docs/notes/charles.md): his A02 handler FUN_8011C52C binds 15 render records from his model
// (TOMBA2.DAT entry 11) and A02's record template, points his animation at the resident human
// sequence table, and each frame enqueues, steps and transforms the node. This owner spawns the same
// node in any area, keeps his model and template in the title data window (Core::mapTitleData) since
// no area keeps them resident, and steers him from the second pad where his scripts would.
#pragma once

#include "player/charles_body.h"

#include <cstdint>

struct Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::player {

class Charles {
public:
  // The node's handler: the title data window holds no code, so no guest jump reaches this key.
  static constexpr std::uint32_t kHandler = 0x9F000000u;

  // ObjectList::walkAll, before the object walk: drop-in and drop-out on controller 2's Start, and the node
  // spawned or removed to match.
  void frame(Core &core);
  // TransitionState3::walkOnce, a scene's walk that steps only its own actors: he stands still, and steps aside for
  // the area's own Charles.
  void sceneFrame(Core &core);
  // The node's per-frame handler (BehaviorDispatch), with the node in a0.
  void tick(Core &core, std::uint32_t node);
  // Engine::cameraFrame, around the camera driver FUN_8006EC44: before it the camera's distance grows while the two
  // are apart; after it the distance is the area's again and Charles is inside the view the frame draws.
  void beforeCamera(Core &core);
  void afterCamera(Core &core);
  // Controller 2 plays Charles.
  bool joined() const {
    return joined_;
  }
  // Controller 2 leaves; the next frame removes Charles. Start on controller 2 brings him back.
  void dropOut();
  // Tomba_biteStart (0x8001FDB4): his contact pass takes an enemy for his block, any other caller's for Tomba through
  // the original.
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  void fillWindow(Core &core);
  std::uint32_t findNode(Core &core) const;
  void spawn(Core &core);
  void init(Core &core, std::uint32_t node);
  void move(Core &core, std::uint32_t node);
  // Without sector runs: the d-pad walks him on the camera's axes and Cross jumps.
  void steer(Core &core, std::uint32_t node);
  void releaseJump(Core &core, std::uint32_t node);
  // His view position under the scene camera, with the GTE's projection.
  struct View {
    double x, y, z;  // view space
    double h;        // projection plane
    double ofx, ofy; // screen centre
  };
  View viewOf(Core &core, std::uint32_t node) const;
  bool inView(Core &core, std::uint32_t node) const;
  // True when the screen edge held him, false when he was too far out for a step along it.
  bool holdOnScreen(Core &core, std::uint32_t node);
  void keepInView(Core &core, std::uint32_t node);
  double pullTarget(Core &core, std::uint32_t node) const;
  void placeBeside(Core &core, std::uint32_t node);
  // The terrain snap on sector runs; without them the area's own wall push, as Tomba's walk runs it.
  void keepOnGround(Core &core, std::uint32_t node);
  struct Spot {
    std::uint32_t position[3]; // 16.16 x, y, z
    std::uint8_t sector;
  };
  Spot entrySpot(Core &core) const;
  bool spotClear(Core &core, const Spot &spot) const;
  void placeAtEntry(Core &core, std::uint32_t node);
  bool retailPresent(Core &core) const;

  bool joined_ = false;
  bool dropped_ = false;       // controller 2 dropped out this frame
  bool placePending_ = false;  // placed before the scene had a camera
  bool arriving_ = false;      // an area or entry change: he starts where Tomba's arrival started
  std::uint16_t place_ = 0;    // area and entry, to put him beside Tomba when they change
  std::uint16_t held_ = 0;     // controller 2's buttons this frame, active-high
  std::uint16_t jumpHeld_ = 0; // the buttons his last step saw, for Cross's edge
  std::uint8_t jumpFrames_ = 0; // frames Cross was held into his jump, as Tomba's G+0x167
  std::uint32_t templateOffset_ = 0;
  CharlesBody body_;
  bool stepped_ = false;          // his node ran this frame's step
  double pull_ = 0.0;             // how far the camera is pulled back, world units
  std::int16_t distance_ = 0;     // the area's camera distance word, while the pulled one is in place
  std::int16_t pulledDistance_ = 0;
  bool pulled_ = false;
};

} // namespace tomba::player

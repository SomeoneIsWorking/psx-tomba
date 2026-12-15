// game/player/charles_body.h — G2, the second Tomba block Charles's moves run on (plan 0064, "Charles plays as Tomba
// does").
//
// Tomba's mode table FUN_80058918 and its modes address the block they are given in a0. G2 is a copy of G that the
// mode table steps with controller 2 in the pad words; Charles's node takes its position and facing, and shows a
// sequence of his own for what G2 does. G2 is never drawn: its part records are stand-ins in the title data window, so
// the pose writes of Tomba's animation step land there.
#pragma once

#include <cstdint>

struct Core;

namespace tomba::player {

class CharlesBody {
public:
  static constexpr std::uint32_t kBlockBytes = 0x184u; // G's, FUN_8007A810's clear
  static constexpr std::uint32_t kParts = 17u;          // Tomba's part records, G+0xC0
  static constexpr std::uint32_t kRecordBytes = 0x44u;  // RenderRecordPool's stride
  static constexpr std::uint32_t kWindowBytes = kBlockBytes + 0xCu + kParts * kRecordBytes;

  // G2 at `base` in the title data window, its stand-in records after it.
  void place(std::uint32_t base) {
    block_ = base;
  }
  // A fresh G2 standing where the node stands: Tomba's block with its modes at rest and its records the stand-ins.
  void seed(Core &core, std::uint32_t node);
  enum class Step : std::uint8_t {
    kMoved,   // G2 ran its mode for the frame and the node follows it
    kStill,   // nothing may move him this frame (a scene's cue)
    kLost,    // a hazard or fall took G2: he goes back beside Tomba
  };
  // One frame of G2 with controller 2's buttons (active-high, `Pad_sample`'s form).
  Step step(Core &core, std::uint32_t node, std::uint16_t held);
  // The sequence G2's mode chose (+0x46), or the swing while his throw's pose plays. Tomba's and Charles's sequences share the resident table 0x80017FE8's ids
  // (stand 2, walk 8, jump 0x14), each played from his own poses.
  std::uint32_t sequence(Core &core) const;

private:
  std::uint32_t records() const {
    return block_ + kBlockBytes + 0xCu;
  }
  void syncFromNode(Core &core, std::uint32_t node);
  void syncToNode(Core &core, std::uint32_t node) const;
  void throwShot(Core &core, std::uint32_t node);

  std::uint32_t block_ = 0;
  std::uint16_t held_ = 0;      // last frame's buttons G2 saw, for the press and release edges
  std::uint16_t square_ = 0;    // last frame's Square, for his throw's press
  std::uint8_t throwFrames_ = 0; // frames left of his throw's pose
  std::uint32_t nodeX_ = 0;     // the node's position as G2 last left it: anything else moved him since
  std::uint32_t nodeZ_ = 0;
  std::uint32_t nodeY_ = 0;
};

} // namespace tomba::player

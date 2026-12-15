// game/player/charles_body.cpp — G2, Charles's moves on Tomba's mode code; see charles_body.h.
#include "player/charles_body.h"

#include "core.h"
#include "guest_call.h"
#include "input/pad_edges.h"
#include "player/actor_tomba.h"
#include "player/tomba_step.h"

#include <iterator>

namespace tomba::player {
namespace {

namespace field = tomba::tomba_field;

// The pad words Tomba's modes read (FUN_800788AC writes them each frame from Pad_sample).
constexpr std::uint32_t kPadCurrent = 0x800ECF54u; // u16 held, then u16 last frame's
constexpr std::uint32_t kPadReleased = 0x800F23A4u;
constexpr std::uint32_t kCutsceneCue = 0x1F800137u; // the letterbox cue: a scene takes Tomba

constexpr std::uint32_t kTurnBias = 0x80055C9Cu; // (actor, run heading): the run's turn sides 0x1F80016C/E
constexpr std::uint32_t kModeTable = 0x80058918u; // (actor): G+5's mode
constexpr std::uint32_t kRecordsField = 0xC0u;
constexpr std::uint32_t kFacing = 0x56u;
constexpr std::uint32_t kRunHeading = 0x140u; // the run's heading, which the turn bias takes (TombaState::facing)
constexpr std::uint32_t kOuterState = 4u;  // frameTick's state: 1 runs the mode table
constexpr std::uint8_t kRunning = 1u;
constexpr std::int16_t kNodeFeet = 0x80; // his node's +0x84, from FUN_8011C52C

std::int16_t s16(Core &core, std::uint32_t address) {
  return static_cast<std::int16_t>(core.mem_r16(address));
}

// Modes that act on more than the block they are given: the area overlays' and scenes' modes, and Tomba's model
// change (0x3A streams his model into slot 0x2F). G2 stands instead.
bool modeAllowed(std::uint8_t mode) {
  switch (mode) {
  case 0x18:
  case 0x1A:
  case 0x1D:
  case 0x29:
  case 0x2A:
  case 0x2B:
  case 0x2C:
  case 0x33:
  case 0x34:
  case 0x35:
  case 0x36:
  case 0x37:
  case 0x3A:
  case 0x3B:
    return false;
  default:
    return mode <= 0x3B;
  }
}

// What his modes write besides G2, measured over his walk, run, jump, attack and grab (plan 0064 step 0): the floor and
// collision query temporaries every caller rewrites (0x1F8001A2.., 0x1F8001BC.., 0x1F8001E0..), the nodes his dust
// puffs and sounds take (the 0xD0 pool's free head 0x800E8098 and count 0x800E7E7C, the effect nodes), and Tomba's own
// words, kept here as Tomba left them: the turn sides 0x1F80016C/E, the floor height 0x1F80019E, the fall sound latch
// 0x1F800212 and the grounded flag 0x800BF81E (FUN_8005ACC8).
constexpr std::uint32_t kKeptWords[] = {0x1F80016Cu, 0x1F80019Cu, 0x1F800210u, 0x800BF81Cu};

// Controller 2's buttons G2 reads: the d-pad and Cross. Square swings Tomba's weapon from his weapon nodes and Circle's
// grab follows G (Tomba_biteStart), so neither reaches G2.
constexpr std::uint16_t kBodyButtons = 0x00F0u | 0x4000u;

} // namespace

void CharlesBody::seed(Core &core, std::uint32_t node) {
  const std::uint32_t g = ActorTomba::G_ADDR;
  for (std::uint32_t at = 0; at < kBlockBytes; at += 4u) {
    core.mem_w32(block_ + at, core.mem_r32(g + at));
  }
  for (std::uint32_t part = 0; part < kParts; ++part) {
    const std::uint32_t tombas = core.mem_r32(g + kRecordsField + part * 4u);
    const std::uint32_t standIn = records() + part * kRecordBytes;
    for (std::uint32_t at = 0; at < kRecordBytes; at += 4u) {
      core.mem_w32(standIn + at, tombas != 0u ? core.mem_r32(tombas + at) : 0u);
    }
    core.mem_w32(block_ + kRecordsField + part * 4u, tombas != 0u ? standIn : 0u);
  }
  core.mem_w8(block_ + kOuterState, kRunning);
  for (const std::uint32_t at : {field::kMode, field::kSubstate, field::kPhase}) {
    core.mem_w8(block_ + at, 0u);
  }
  core.mem_w32(block_ + field::kTarget, 0u);
  for (const std::uint32_t at : {field::kRunSpeed, field::kVelocityY, field::kDropVelocity, field::kGroundSpeed}) {
    core.mem_w16(block_ + at, 0u);
  }
  core.mem_w8(block_ + field::kApexLatch, 0u);
  core.mem_w8(block_ + field::kAirState, 0u);
  core.mem_w8(block_ + field::kAirFrames, 0u);
  core.mem_w16(block_ + kFacing, core.mem_r16(node + kFacing));
  syncFromNode(core, node);
  held_ = 0;
}

void CharlesBody::syncFromNode(Core &core, std::uint32_t node) {
  core.mem_w32(block_ + field::kX, core.mem_r32(node + 0x2Cu));
  core.mem_w32(block_ + field::kZ, core.mem_r32(node + 0x34u));
  const std::int32_t lift = s16(core, block_ + field::kLean) - kNodeFeet;
  core.mem_w32(block_ + field::kY, core.mem_r32(node + 0x30u) - static_cast<std::uint32_t>(lift << 16));
  core.mem_w8(block_ + 0x2Au, core.mem_r8(node + 0x2Au));
  nodeX_ = core.mem_r32(node + 0x2Cu);
  nodeY_ = core.mem_r32(node + 0x30u);
  nodeZ_ = core.mem_r32(node + 0x34u);
}

void CharlesBody::syncToNode(Core &core, std::uint32_t node) const {
  core.mem_w32(node + 0x2Cu, core.mem_r32(block_ + field::kX));
  core.mem_w32(node + 0x34u, core.mem_r32(block_ + field::kZ));
  const std::int32_t lift = s16(core, block_ + field::kLean) - kNodeFeet;
  core.mem_w32(node + 0x30u, core.mem_r32(block_ + field::kY) + static_cast<std::uint32_t>(lift << 16));
  core.mem_w8(node + 0x2Au, core.mem_r8(block_ + 0x2Au));
  core.mem_w16(node + kFacing, core.mem_r16(block_ + kFacing));
}

std::uint32_t CharlesBody::sequence(Core &core) const {
  return core.mem_r8(block_ + field::kAnimation);
}

CharlesBody::Step CharlesBody::step(Core &core, std::uint32_t node, std::uint16_t held) {
  if (core.mem_r8(kCutsceneCue) != 0u) {
    held_ = held;
    return Step::kStill;
  }
  // Placed, pushed out by an object or restored from a state since G2 last moved him.
  if (core.mem_r32(node + 0x2Cu) != nodeX_ || core.mem_r32(node + 0x30u) != nodeY_ ||
      core.mem_r32(node + 0x34u) != nodeZ_) {
    syncFromNode(core, node);
  }
  if (core.mem_r8(block_ + kOuterState) != kRunning || !modeAllowed(core.mem_r8(block_ + field::kMode))) {
    seed(core, node);
  }
  // What he stands on: the pair pass's object for his node (cleared after each of his steps), else the floor probe
  // Tomba_groundCheck runs.
  core.mem_w8(block_ + field::kLanded, core.mem_r8(node + field::kLanded));
  held = static_cast<std::uint16_t>(held & kBodyButtons);
  std::uint32_t kept[std::size(kKeptWords)];
  for (std::size_t i = 0; i < std::size(kKeptWords); ++i) {
    kept[i] = core.mem_r32(kKeptWords[i]);
  }
  const std::uint16_t padCurrent = core.mem_r16(kPadCurrent);
  const std::uint16_t padPrevious = core.mem_r16(kPadCurrent + 2u);
  const std::uint16_t padPressed = core.mem_r16(PadEdges::kPressed);
  const std::uint16_t padReleased = core.mem_r16(kPadReleased);
  core.mem_w16(kPadCurrent, held);
  core.mem_w16(kPadCurrent + 2u, held_);
  core.mem_w16(PadEdges::kPressed, static_cast<std::uint16_t>(held & ~held_));
  core.mem_w16(kPadReleased, static_cast<std::uint16_t>(held_ & ~held));
  held_ = held;

  psx::cpu::callGuestNow(core, "CharlesBody::step", kTurnBias, block_,
                         static_cast<std::uint32_t>(static_cast<std::int32_t>(s16(core, block_ + kRunHeading))));
  psx::cpu::callGuestNow(core, "CharlesBody::step", kModeTable, block_);
  core.mem_w16(kPadCurrent, padCurrent);
  core.mem_w16(kPadCurrent + 2u, padPrevious);
  core.mem_w16(PadEdges::kPressed, padPressed);
  core.mem_w16(kPadReleased, padReleased);
  for (std::size_t i = 0; i < std::size(kKeptWords); ++i) {
    core.mem_w32(kKeptWords[i], kept[i]);
  }

  if (core.mem_r8(block_ + kOuterState) != kRunning) {
    return Step::kLost; // the hazard group (2) or a scene's hold
  }
  syncToNode(core, node);
  nodeX_ = core.mem_r32(node + 0x2Cu);
  nodeY_ = core.mem_r32(node + 0x30u);
  nodeZ_ = core.mem_r32(node + 0x34u);
  return Step::kMoved;
}

} // namespace tomba::player

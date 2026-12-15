// game/player/charles_body.cpp — G2, Charles's moves on Tomba's mode code; see charles_body.h.
#include "player/charles_body.h"

#include "core.h"
#include "guest_call.h"
#include "input/pad_edges.h"
#include "player/actor_tomba.h"
#include "player/tomba_step.h"

#include <algorithm>
#include <iterator>
#include <utility>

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

// His throw (plan 0064 step 2): Square sends the game's kind-11 shot from his hand. FUN_800534B0 spawns it on the weapon
// list from the actor it is given; its first two ticks (FUN_8006923C, FUN_8006B020) put it at Tomba's hand record
// (G+0xC0 part 7, read by FUN_80051614), which points at his hand's record while they run.
constexpr std::uint16_t kThrowButton = 0x8000u;
constexpr std::uint32_t kSpawnWeapon = 0x800534B0u; // (actor, 0, 0, kind)
constexpr std::uint32_t kWeaponList = 0x800F2738u;  // live weapon objects, +0x24 next
constexpr std::uint32_t kShotKind = 11u;
constexpr std::uint32_t kShotsLive = 0x1F800251u;   // kind-11 shots in flight
constexpr std::uint32_t kHand = 7u;
constexpr std::uint32_t kPackAim = 0x80055E28u;    // (actor, 0): the held d-pad and the side he faces into +0x14A
constexpr std::uint32_t kTick = 0x1Cu;
constexpr std::uint32_t kNext = 0x24u;
constexpr std::uint32_t kShotAim = 0x46u;        // G+0x14A as spawned: bit 0 the side
constexpr std::uint32_t kHitRadiusField = 0x80u; // the weapon passes' reach: the sum of both
constexpr std::uint8_t kSwingSequence = 0x10u;
constexpr std::uint8_t kThrowFrames = 12u;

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
  throwFrames_ = 0;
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
  return throwFrames_ != 0u ? kSwingSequence : core.mem_r8(block_ + field::kAnimation);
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
  const bool throws = (held & ~square_ & kThrowButton) != 0u;
  square_ = static_cast<std::uint16_t>(held & kThrowButton);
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
  if (throws && core.mem_r8(kShotsLive) == 0u && core.mem_r8(block_ + kOuterState) == kRunning) {
    psx::cpu::callGuestNow(core, "CharlesBody::step", kPackAim, block_, 0u); // with his pad and turn sides in place
    throwShot(core, node);
  }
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
  if (throwFrames_ != 0u) {
    --throwFrames_;
  }
  return Step::kMoved;
}

void CharlesBody::throwShot(Core &core, std::uint32_t node) {
  const std::uint32_t hand = core.mem_r32(node + kRecordsField + kHand * 4u);
  if (hand == 0u) {
    return;
  }
  std::uint32_t before[32];
  std::size_t count = 0;
  for (std::uint32_t w = core.mem_r32(kWeaponList); w != 0u && count < std::size(before); w = core.mem_r32(w + kNext)) {
    before[count++] = w;
  }
  psx::cpu::callGuestNow(core, "CharlesBody::throwShot", kSpawnWeapon, block_, 0u, 0u, kShotKind);
  std::uint32_t shot = 0;
  for (std::uint32_t w = core.mem_r32(kWeaponList); w != 0u; w = core.mem_r32(w + kNext)) {
    if (std::find(before, before + count, w) == before + count) {
      shot = w;
      break;
    }
  }
  if (shot == 0u) {
    return; // the weapon list is full
  }
  const std::uint32_t tombasHand = ActorTomba::G_ADDR + kRecordsField + kHand * 4u;
  const std::uint32_t kept = core.mem_r32(tombasHand);
  core.mem_w32(tombasHand, hand);
  for (int tick = 0; tick < 2; ++tick) {
    psx::cpu::callGuestNow(core, "CharlesBody::throwShot", core.mem_r32(shot + kTick), shot);
  }
  core.mem_w32(tombasHand, kept);
  // Out past his own hit radius on the side it flies (the path's direction +0x48/+0x4C in 1/256, reversed by the side
  // bit of +0x46), or the area's weapon pass spends it on him.
  const std::int32_t gap = (s16(core, node + kHitRadiusField) + s16(core, shot + kHitRadiusField) + 1) *
                           ((core.mem_r8(shot + kShotAim) & 1u) != 0u ? -1 : 1);
  for (const auto [at, axis] : {std::pair{0x2Cu, 0x48u}, std::pair{0x34u, 0x4Cu}}) {
    const std::int32_t step = s16(core, shot + axis) * gap / 256;
    core.mem_w32(shot + at, core.mem_r32(node + at) + static_cast<std::uint32_t>(step << 16));
  }
  throwFrames_ = kThrowFrames;
}

} // namespace tomba::player

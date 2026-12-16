// game/player/charles_body.cpp — G2, Charles's moves on Tomba's mode code; see charles_body.h.
#include "player/charles_body.h"

#include "core.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "input/pad_edges.h"
#include "player/actor_tomba.h"
#include "player/tomba_step.h"
#include "player/water_entry.h"

#include <algorithm>
#include <cmath>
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
// +0x5F bit 2: ActorTomba_settleStep's hit, which FUN_8002288C keeps one frame.
constexpr std::uint8_t kWallThisFrame = 4u;
constexpr std::uint32_t kRunDirection = 0x48u; // s16 x, then z at +0x4C: the run's direction, which +0x44 scales
constexpr std::uint8_t kRunning = 1u;
constexpr std::int16_t kNodeFeet = 0x80; // his node's +0x84, from FUN_8011C52C

std::int16_t s16(Core &core, std::uint32_t address) {
  return static_cast<std::int16_t>(core.mem_r16(address));
}

// Modes that act on more than the block they are given: the area overlays' and scenes' modes, and Tomba's model
// change (0x3A streams his model into slot 0x2F). G2 stands instead. The swim, 0x1D, is the area's own mode: in areas 0,
// 6, 8 and 14 it moves the block it is given and reads only the floor and pad temporaries (A00 FUN_8010A7F8, A06
// FUN_80112838, A0E FUN_8010AB24 and A08 FUN_801100F4 with their helpers).
constexpr std::uint32_t kAreaByte = 0x800BF870u;
constexpr std::uint8_t kSwimMode = 0x1Du;
constexpr std::uint8_t kCarrySwimMode = 0x32u;

bool swimArea(std::uint8_t area) {
  return area == 0u || area == 6u || area == 8u || area == 0xEu;
}

bool modeAllowed(Core &core, std::uint8_t mode) {
  switch (mode) {
  case kSwimMode:
    return swimArea(core.mem_r8(kAreaByte));
  case 0x18:
  case 0x1A:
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

// Scratch words the modes keep across frames: the junction word (0x1F80018E, which Tomba's interaction walks also set
// for the door, talk and sign he faces) and its two headings (Tomba_junctionTurn 0x800559F4, modes 10 and 11), and the
// water surface the swim bobs at (0x1F80019E, TombaSwim_bob). G2 has his own, so neither sees the other's and G2 never
// acts on what Tomba faces.
constexpr std::uint32_t kModeWords[] = {0x1F80018Eu, 0x1F800194u, 0x1F800196u, 0x1F80019Eu};
constexpr std::size_t kSurfaceWord = 3u;

// His grab (Tomba's bite): the movers the area's Tomba contact walk answers through ActorTomba_type7Interact
// (0x800235A0), which meets them through CollisionResolve_classifyBodyContact and takes one he lands on through
// FUN_8001FF7C and Tomba_biteStart (hold 1, mode 3). Only A00's walk FUN_801130C4 (kind 7) and A04's FUN_8010F1CC
// (kind 0x27) call it; the other areas answer their enemies with overlay handlers that also start events, which G2
// may not.
struct EnemyKind {
  std::uint8_t area;
  std::uint8_t kind;
};
constexpr EnemyKind kEnemyKinds[] = {{0u, 0x07u}, {4u, 0x27u}};
constexpr std::uint32_t kEnemyContact = 0x800235A0u; // (actor, mover)
constexpr std::uint32_t kMovers = 0x1F80013Cu;       // queue A: this frame's movers
constexpr std::uint32_t kMoverCount = 0x1F800144u;
constexpr std::uint32_t kVitalityField = 0x16Eu; // FUN_8001FF7C hurts a block with vitality: G2 meets them with none
constexpr std::uint32_t kStatusField = 0x174u;   // ailments and their HUD notes (FUN_80058304): none of Tomba's
constexpr std::uint32_t kHoldField = 0x78u;
constexpr std::uint32_t kDrop = 0x80053D90u; // (actor): lets go of what it holds, as a scene's hold does

// Tomba_biteStart's callees, each on the block it is given.
constexpr std::uint32_t kContactAngle = 0x1F80009Cu;
constexpr std::uint32_t kTargetReset = 0x80053D0Cu; // (actor): forgets the climbable +0x158
constexpr std::uint32_t kSetPose = 0x80054D14u;     // Engine_walkStart (actor, pose, blend)
constexpr std::uint32_t kBounce = 0x800538E0u;      // (actor, position, 0)
constexpr std::uint32_t kBiteSpark = 0x800312D4u;   // (effect, position, -20)
constexpr std::uint32_t kBounceSpark = 0x80031470u; // (1, position, 0, heading)
constexpr std::uint32_t kSfx = 0x80074590u;
constexpr std::uint8_t kSpinPose = 0xE5u; // the pose that bounces off rather than bites
constexpr std::uint32_t kBiteFrameSize = 0x30u;

// Tomba's hold and throw: his bite and carry poses have no counterpart among Charles's, so the carry plays his own jump,
// walk or stand, and the throw (Tomba's 0x22..0x25) his swing.
constexpr std::uint8_t kHoldMode = 3u;
constexpr std::uint8_t kCarryMode = 0x10u;
constexpr std::uint8_t kJunctionMode = 10u; // a turn onto the sector a junction cell links, up or down the screen
constexpr std::uint8_t kJunctionWalkMode = 11u;
constexpr std::uint8_t kFirstThrowPose = 0x22u;
constexpr std::uint8_t kLastThrowPose = 0x25u;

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
constexpr std::uint8_t kThrowFrames = 12u;

} // namespace

void CharlesBody::seed(Core &core, std::uint32_t node) {
  release(core);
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
  core.mem_w8(block_ + kHoldField, 0u);
  core.mem_w8(block_ + kStatusField, 0u);
  core.mem_w32(block_ + 0x158u, 0u);
  std::fill(std::begin(modeWords_), std::end(modeWords_), std::uint16_t{0});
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
  if (throwFrames_ != 0u) {
    return kSwing;
  }
  const std::uint8_t pose = core.mem_r8(block_ + field::kAnimation);
  switch (core.mem_r8(block_ + field::kMode)) {
  case kHoldMode:
  case kCarryMode:
    if (pose >= kFirstThrowPose && pose <= kLastThrowPose) {
      return kSwing;
    }
    break;
  case kJunctionMode:
  case kJunctionWalkMode:
  case kSwimMode:
  case kCarrySwimMode:
    break;
  default:
    return pose;
  }
  if (core.mem_r8(block_ + field::kAirState) != 0u) {
    return kJump;
  }
  return s16(core, block_ + field::kRunSpeed) != 0 ? kWalk : kStand;
}

CharlesBody::Step CharlesBody::step(Core &core, std::uint32_t node, std::uint16_t held) {
  if (core.mem_r8(kCutsceneCue) != 0u) {
    held_ = held;
    return Step::kStill;
  }
  // Placed, pushed out by an object or restored from a state since G2 last moved him.
  if (core.mem_r32(node + 0x2Cu) != nodeX_ || core.mem_r32(node + 0x30u) != nodeY_ ||
      core.mem_r32(node + 0x34u) != nodeZ_) {
    pushedBack(core, node);
    syncFromNode(core, node);
  }
  if (core.mem_r8(block_ + kOuterState) != kRunning || !modeAllowed(core, core.mem_r8(block_ + field::kMode))) {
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
  std::uint16_t tombasWords[std::size(kModeWords)];
  for (std::size_t i = 0; i < std::size(kModeWords); ++i) {
    tombasWords[i] = core.mem_r16(kModeWords[i]);
    core.mem_w16(kModeWords[i], modeWords_[i]);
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

  // FUN_8002288C, the head of Tomba's frame: the wall answer lasts one frame past the probe or edge that gave it.
  if ((core.mem_r8(block_ + field::kWall) & kWallThisFrame) == 0u) {
    core.mem_w8(block_ + field::kWall, 0u);
  }
  core.mem_w8(block_ + field::kWallProbe, 0u);
  psx::cpu::callGuestNow(core, "CharlesBody::step", kTurnBias, block_,
                         static_cast<std::uint32_t>(static_cast<std::int32_t>(s16(core, block_ + kRunHeading))));
  psx::cpu::callGuestNow(core, "CharlesBody::step", kModeTable, block_);
  if (throws && core.mem_r8(kShotsLive) == 0u && core.mem_r8(block_ + kOuterState) == kRunning) {
    psx::cpu::callGuestNow(core, "CharlesBody::step", kPackAim, block_, 0u); // with his pad and turn sides in place
    throwShot(core, node);
  }
  contacts(core, node);
  for (std::size_t i = 0; i < std::size(kModeWords); ++i) {
    modeWords_[i] = core.mem_r16(kModeWords[i]);
    core.mem_w16(kModeWords[i], tombasWords[i]);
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

// An object's push-out (CollisionResolve_cylinderResolve answers G's with +0x5F, his node's with none) or the screen
// edge put him back: a wall to the run on the side he was put back from. A step longer than his hitbox is a placement.
void CharlesBody::pushedBack(Core &core, std::uint32_t node) {
  const double dx = static_cast<std::int32_t>(nodeX_ - core.mem_r32(node + 0x2Cu)) / 65536.0;
  const double dz = static_cast<std::int32_t>(nodeZ_ - core.mem_r32(node + 0x34u)) / 65536.0;
  if (std::sqrt(dx * dx + dz * dz) <= s16(core, node + kHitRadiusField)) {
    meetWall(core, dx, dz);
  }
}

// Side 0 is the run's positive direction (RunSpeed's direction 0), side 1 the negative.
void CharlesBody::meetWall(Core &core, double outX, double outZ) {
  const double along = outX * s16(core, block_ + kRunDirection) + outZ * s16(core, block_ + kRunDirection + 4u);
  if (along == 0.0) {
    return;
  }
  core.mem_w8(block_ + field::kWall, static_cast<std::uint8_t>((along > 0.0 ? 0u : 1u) | kWallThisFrame));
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

void CharlesBody::contacts(Core &core, std::uint32_t node) {
  if (core.mem_r8(block_ + kOuterState) != kRunning) {
    return;
  }
  const std::uint8_t area = core.mem_r8(kAreaByte);
  const auto entry =
      std::find_if(std::begin(kEnemyKinds), std::end(kEnemyKinds), [&](const EnemyKind &e) { return e.area == area; });
  if (entry == std::end(kEnemyKinds)) {
    return;
  }
  const std::uint16_t vitality = core.mem_r16(block_ + kVitalityField);
  core.mem_w16(block_ + kVitalityField, 0u);
  contacting_ = true;
  const std::uint32_t movers = core.mem_r32(kMovers);
  const std::uint32_t count = core.mem_r8(kMoverCount);
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::uint32_t mover = core.mem_r32(movers + i * 4u);
    if (mover == node || (core.mem_r8(mover) & 1u) == 0u || core.mem_r8(mover + 2u) != entry->kind) {
      continue;
    }
    psx::cpu::callGuestNow(core, "CharlesBody::contacts", kEnemyContact, block_, mover);
    if (core.mem_r32(block_ + field::kTarget) == mover) {
      break; // he took it
    }
  }
  contacting_ = false;
  core.mem_w16(block_ + kVitalityField, vitality);
}

void CharlesBody::release(Core &core) {
  if (block_ == 0u || core.mem_r8(block_ + kHoldField) == 0u || core.mem_r32(block_ + field::kTarget) == 0u) {
    return;
  }
  psx::cpu::callGuestNow(core, "CharlesBody::release", kDrop, block_);
  core.mem_w32(block_ + field::kTarget, 0u);
}

bool CharlesBody::swim(Core &core, std::uint16_t attribute, std::int16_t surface) {
  const std::uint8_t mode = core.mem_r8(block_ + field::kMode);
  if (mode == kSwimMode || mode == kCarrySwimMode) {
    return true;
  }
  if (!swimArea(core.mem_r8(kAreaByte))) {
    return false;
  }
  core.mem_w16(block_ + field::kFloorAttribute, attribute);
  modeWords_[kSurfaceWord] = static_cast<std::uint16_t>(surface); // as Tomba_groundCheck sets it from the floor
  return WaterEntry::startSwim(core, block_) && core.mem_r8(block_ + field::kMode) == kSwimMode;
}

// Tomba_biteStart with G2 for G: a0 the enemy, a1 the hold (negative for a scene's), a2 the mode, a3 the pose.
bool CharlesBody::bite(Core &core) {
  if (!contacting_) {
    return false;
  }
  const std::uint32_t enemy = core.r[psx::cpu::kA0];
  const std::uint32_t hold = core.r[psx::cpu::kA1];
  const std::uint32_t mode = core.r[psx::cpu::kA2];
  const std::uint32_t pose = core.r[psx::cpu::kA3];
  psx::cpu::GuestFrameScope frame(core, core.r[psx::cpu::kSp] - kBiteFrameSize);
  const std::uint32_t g2 = block_;
  const bool spin = core.mem_r8(g2 + field::kAnimation) == kSpinPose;
  const auto call = [&](std::uint32_t fn, auto... args) { psx::cpu::callGuestNow(core, "CharlesBody::bite", fn, args...); };
  if ((hold & 0x8000u) != 0u || mode == kCarryMode || !spin) {
    core.mem_w8(g2 + kHoldField, hold & 0xFu);
    core.mem_w8(g2 + field::kApexLatch, 2u);
    core.mem_w8(g2 + kOuterState, kRunning);
    core.mem_w16(g2 + field::kGroundSpeed, 0u);
    core.mem_w8(g2 + field::kMode, mode);
    core.mem_w8(g2 + field::kSubstate, 0u);
    call(kSetPose, g2, pose, spin ? 0u : 4u);
    call(kTargetReset, g2);
    for (const auto [at, value] : {std::pair{0u, 2u}, std::pair{4u, 2u}, std::pair{5u, 1u}, std::pair{6u, 0u}}) {
      core.mem_w8(enemy + at, static_cast<std::uint8_t>(value));
    }
    core.mem_w32(g2 + field::kTarget, enemy);
    call(kBiteSpark, 7u, g2 + field::kX, static_cast<std::uint32_t>(-0x14));
  } else {
    for (const auto [at, value] : {std::pair{0u, 2u}, std::pair{4u, 2u}, std::pair{5u, 2u}, std::pair{6u, 0u}}) {
      core.mem_w8(enemy + at, static_cast<std::uint8_t>(value));
    }
    core.mem_w8(enemy + 0x2Bu, static_cast<std::uint8_t>((core.mem_r32(kContactAngle) + 0x800u) >> 4));
    core.mem_w8(g2 + field::kMode, 2u);
    core.mem_w8(g2 + field::kSubstate, 1u);
    core.mem_w8(g2 + field::kPhase, 0u);
    core.mem_w8(g2 + field::kAirState, 1u);
    core.mem_w8(g2 + field::kApexLatch, 0u);
    core.mem_w8(g2 + field::kLanded, 0u);
    call(kTargetReset, g2);
    call(kSfx, 0x1Du, 0u, 0u);
    core.mem_w16(g2 + field::kGroundSpeed, 0u);
    call(kSetPose, g2, 0x13u, 2u);
    if (core.mem_r8(g2 + 0x181u) == 0u) {
      call(kBounce, g2, g2 + field::kX, 0u);
    } else {
      core.mem_w8(g2 + 0x181u, 0u);
    }
    const std::uint32_t at = core.r[psx::cpu::kSp] + 0x10u;
    core.mem_w16(at + 2u, core.mem_r16(g2 + field::kX + 2u));
    core.mem_w16(at + 6u, static_cast<std::uint16_t>(core.mem_r16(g2 + field::kY + 2u) + core.mem_r16(g2 + field::kLean)));
    core.mem_w16(at + 0xAu, core.mem_r16(g2 + field::kZ + 2u));
    call(kBounceSpark, 1u, at, 0u, g2 + kFacing);
    call(kSfx, 0xDu, static_cast<std::uint32_t>(-6), 0u);
  }
  core.r[psx::cpu::kV0] = 1u;
  return true;
}

} // namespace tomba::player

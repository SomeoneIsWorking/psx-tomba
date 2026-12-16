// game/player/charles.cpp — Charles on controller 2; see charles.h and docs/plans/0064-charles-co-op.md.
#include "player/charles.h"

#include "core.h"
#include "core/debug/dev_warp.h"
#include "core/overrides/native_override_catalog.h"
#include "disc_file.h"
#include "engine_types.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "gte_registers.h"
#include "guest_call.h"
#include "host_input.h"
#include "player/actor_tomba.h"
#include "player/airborne.h"
#include "player/charles_body.h"
#include "player/water_entry.h"
#include "render/camera_lattice.h"
#include "render/render.h"
#include "render/wide_window.h"
#include "world/area_entries.h"

#include <lucent/log.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <span>
#include <utility>
#include <vector>

namespace tomba::player {
namespace {

// Where the model and the record template come from (tomba2-decomp docs/notes/charles.md).
constexpr const char *kIndexFile = "\\CD\\TOMBA2.IDX";
constexpr const char *kDataFile = "\\CD\\TOMBA2.DAT";
constexpr const char *kTemplateFile = "\\BIN\\A02.BIN";
constexpr std::uint32_t kIndexModelEntries = 0x100u; // every set's model table, which Asset_loadTexgroup copies
constexpr std::uint32_t kCharlesEntryWord = 22u;     // entry 11's start; its end follows
constexpr std::uint32_t kModeOverlayBase = 0x80108F9Cu;
constexpr std::uint32_t kTemplate = 0x801290E0u; // A02's template, FUN_8011C52C's recordArrayInit argument
constexpr std::uint32_t kParts = 15u;
constexpr std::uint32_t kTemplateBytes = kParts * 8u;

// The window: the model at its base, the template after it.
constexpr std::uint32_t kWindowBytes = 0x4000u;
constexpr std::uint32_t kWindowModel = Charles::kHandler;

constexpr std::uint32_t kPadBuf2 = 0x800BF51Au; // g_PadBuf2: status byte, id, buttons (active-low)
constexpr std::uint32_t kCameraYaw = 0x1F8000F2u;
constexpr std::uint32_t kFloorY = 0x1F8001A4u; // Collision_floorAt's floor height
constexpr std::uint32_t kCameraTranslation = render::CameraLattice::kCameraMatrix + 0x14u; // s32 x, y, z
constexpr std::uint32_t kAreaByte = 0x800BF870u;  // the area, and A0x is its mode overlay
constexpr std::uint32_t kEntryByte = 0x800BF871u; // the entry it was reached by
// The camera's distance from what it looks at, negative: the eye radius FUN_8006E464 and the area overlays' camera
// modes place the eye at, which the areas' own camera events set.
constexpr std::uint32_t kCameraDistance = 0x1F8000EEu;
// The pull-back: his origin kept within this share of the view's half extents, by at most this share of the area's
// distance, eased this share of the way each frame and by at most kPullStep units.
constexpr double kPullFit = 0.8;
constexpr double kPullMost = 1.0 / 3.0;
constexpr double kPullEase = 1.0 / 8.0;
constexpr double kPullStep = 24.0;
constexpr std::uint32_t kHitRadiusField = 0x80u;  // an actor's XZ hitbox radius
constexpr std::int16_t kHitRadius = 0xAA;         // his, from FUN_8011C52C
constexpr double kEdgeReach = 1.5; // the view x error of his whole-unit position: under one unit in x and in z
// +0x84, an actor's origin to its feet: Tomba's growth snap keeps G+0x32 + G+0x84 fixed, and his ground probe G+0x62
// is the same height. His, from FUN_8011C52C.
constexpr std::uint32_t kFeetField = 0x84u;
constexpr std::int16_t kFeet = 0x80;
constexpr std::uint32_t kTombaFeet = 0x62u;

// The handlers of the nodes his own scenes spawn (tomba2-decomp docs/notes/charles.md), by area overlay.
struct RetailCharles {
  std::uint8_t area;
  std::uint32_t handler;
};
constexpr RetailCharles kRetailCharles[] = {{1u, 0x8011A27Cu}, {2u, 0x8011C52Cu}, {5u, 0x80113D24u}, {6u, 0x80127C28u}};
constexpr std::uint32_t kListHeads[] = {T2_OBJLIST_HEAD_1, T2_OBJLIST_HEAD_2, 0x800F2738u};

// Actor leaves, each as FUN_8011C52C and its sub-handlers call it.
constexpr std::uint32_t kActorTableSet = 0x800416A8u; // (node, -1, 0): resident sequence table + scene slot 4 poses
constexpr std::uint32_t kActorAnimSet = 0x80041718u;
constexpr std::uint32_t kActorAnimSelect = 0x80041768u;
constexpr std::uint32_t kFloorAt = 0x800489E4u; // (node, y): nonzero with a floor under the node
constexpr std::uint32_t kBiteStart = 0x8001FDB4u; // Tomba_biteStart (enemy, hold, mode, pose)

// His A01 script (0x80135C48, handler FUN_8011A27C) walks him with op36 on sequence 8 at speed byte 0x10, units a
// frame, and stands him on 2 when he arrives; 0x58, his A02 init, is his captive pose. Speed here is 8.8.
constexpr std::uint32_t kAnimWalk = CharlesBody::kWalk;
constexpr std::int32_t kWalkSpeed = 0x10 << 8;
constexpr std::uint32_t kAnimIdle = CharlesBody::kStand;
constexpr std::uint32_t kAnimJump = CharlesBody::kJump; // his freed jump's launch
constexpr std::uint32_t kBlend = 4u;

// He jumps as Tomba does (Airborne): Tomba's launch speed and gravity, 8.8 added to the 16.16 position, braked when
// Cross is let go early.
constexpr std::int16_t kFallCap = 0x3E00; // Tomba_deathFloorFall's cap: with no floor under him, he has fallen out

// Collision_floorAt's attribute: a hazard floor's type, water or death (tomba2-decomp docs/notes/hazard-falls.md).
constexpr std::uint32_t kFloorAttribute = 0x1F8001A6u;
constexpr std::uint16_t kHazard = 0x8000u;
constexpr std::uint16_t kHazardType = 0xF00u;

// Sector runs (*0x1F8001C8, 1-based) carry the side-on areas; an area whose overlay runs Tomba's walk has none, and
// his sector byte there is whatever the area before it left.
bool onSectors(Core &core) {
  return ActorTomba::frameTickFor(core.mem_r8(kAreaByte)) == ActorTomba::kSectorTick;
}

// Without sectors the area overlay's own walk pushes Tomba out of its wall faces: FUN(position, probe), the probe
// (0, G+0x62, 0) at 0x1F8000C0 as his walk modes set it. A03 has none: Tomba rides there.
struct WallPush {
  std::uint8_t area;
  std::uint32_t fn;
};
constexpr WallPush kWallPushes[] = {{2u, 0x801258A4u}, {7u, 0x8012EE08u}, {20u, 0x8011778Cu}};
constexpr std::uint32_t kWallProbe = 0x1F8000C0u;
constexpr std::uint8_t kArea7 = 7u; // A07's walk skips the push while he stands on an object (+0x29 2 or 3)

bool hazardFloor(std::uint16_t attribute) {
  return (attribute & kHazard) != 0u && (WaterEntry::waterFloor(attribute) || (attribute & kHazardType) == 0x700u);
}

constexpr std::uint8_t kMover = 1u;

enum : std::uint8_t { kStateInit = 0, kStateRun = 1, kStateKnocked = 2, kStateGone = 3 };
enum : std::uint8_t { kGrounded = 0, kAirborne = 1 };

std::int16_t s16(Core &core, std::uint32_t address) {
  return static_cast<std::int16_t>(core.mem_r16(address));
}

// His 16.16 y standing on the floor Tomba's origin `y` stands on.
std::uint32_t standingOn(Core &core, std::uint32_t y) {
  return y + (static_cast<std::uint32_t>(s16(core, ActorTomba::G_ADDR + kTombaFeet) - kFeet) << 16);
}

} // namespace

void Charles::fillWindow(Core &core) {
  if (!core.titleData().empty()) {
    return;
  }
  psx::cd::Disc &disc = core.game->disc;
  std::vector<std::uint8_t> range;
  if (!psx::cd::readDiscFileRange(disc, kIndexFile, kIndexModelEntries + kCharlesEntryWord * 4u, 8u, range)) {
    lucent::error("charles", "{} has no model table", kIndexFile);
    std::abort();
  }
  std::uint32_t entry[2];
  std::memcpy(entry, range.data(), sizeof entry);
  std::vector<std::uint8_t> model;
  std::vector<std::uint8_t> tmpl;
  if (entry[1] <= entry[0] || !psx::cd::readDiscFileRange(disc, kDataFile, entry[0], entry[1] - entry[0], model) ||
      !psx::cd::readDiscFileRange(disc, kTemplateFile, kTemplate - kModeOverlayBase, kTemplateBytes, tmpl)) {
    lucent::error("charles", "model 0x{:X}..0x{:X} or template unreadable", entry[0], entry[1]);
    std::abort();
  }
  const std::uint32_t templateOffset = (static_cast<std::uint32_t>(model.size()) + 15u) & ~15u;
  const std::uint32_t bodyOffset = (templateOffset + kTemplateBytes + 15u) & ~15u;
  if (bodyOffset + CharlesBody::kWindowBytes > kWindowBytes) {
    lucent::error("charles", "model of {} bytes leaves no room for his body in the {}-byte window", model.size(),
                  kWindowBytes);
    std::abort();
  }
  const std::span<std::uint8_t> window = core.mapTitleData(kWindowBytes);
  std::copy(model.begin(), model.end(), window.begin());
  std::copy(tmpl.begin(), tmpl.end(), window.begin() + templateOffset);
  templateOffset_ = templateOffset;
  body_.place(kWindowModel + bodyOffset);
  lucent::info("charles", "model {} bytes and template in the title data window", model.size());
}

std::uint32_t Charles::findNode(Core &core) const {
  for (std::uint32_t node = core.mem_r32(T2_OBJLIST_HEAD_1); node != 0u; node = core.mem_r32(node + 0x24u)) {
    if (core.mem_r32(node + 0x1Cu) == kHandler) {
      return node;
    }
  }
  return 0u;
}

bool Charles::retailPresent(Core &core) const {
  const std::uint8_t area = core.mem_r8(kAreaByte);
  for (const RetailCharles &retail : kRetailCharles) {
    if (retail.area != area) {
      continue;
    }
    for (const std::uint32_t head : kListHeads) {
      for (std::uint32_t node = core.mem_r32(head); node != 0u; node = core.mem_r32(node + 0x24u)) {
        if (core.mem_r32(node + 0x1Cu) == retail.handler) {
          return true;
        }
      }
    }
  }
  return false;
}

void Charles::frame(Core &core) {
  const std::uint32_t node = findNode(core);
  if (!ModSettings::charlesCoop()) {
    if (node != 0u) {
      eng(&core).spawn.despawn(node);
    }
    joined_ = false;
    return;
  }
  fillWindow(core);
  const std::uint16_t held =
      core.mem_r8(kPadBuf2) == 0u ? static_cast<std::uint16_t>(~core.mem_r16(kPadBuf2 + 2u)) : std::uint16_t{0};
  if ((held & ~held_ & psx::input::kButtonStart) != 0u) {
    if (joined_) {
      dropOut();
    } else {
      joined_ = true;
      lucent::info("charles", "controller 2 joins as Charles");
    }
  }
  held_ = held;
  if (node != 0u && !joined_ && !dropped_) {
    joined_ = true; // a restored state brought him in
  }
  dropped_ = false;
  const std::uint16_t place = static_cast<std::uint16_t>(core.mem_r8(kAreaByte) << 8 | core.mem_r8(kEntryByte));
  const bool moved = place != place_;
  place_ = place;
  arriving_ = arriving_ || moved;
  // A scene of his own spawns its Charles; ours steps aside until it ends.
  const bool want = joined_ && !retailPresent(core);
  if (want && arriving_ && !spotClear(core, entrySpot(core))) {
    return; // Tomba still stands where he arrived
  }
  if (want && node == 0u) {
    spawn(core);
  } else if (!want && node != 0u) {
    eng(&core).spawn.despawn(node);
  } else if (node != 0u && arriving_) {
    placeAtEntry(core, node);
  }
}

void Charles::sceneFrame(Core &core) {
  const std::uint32_t node = findNode(core);
  if (node != 0u && retailPresent(core)) {
    eng(&core).spawn.despawn(node);
  }
}

void Charles::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kBiteStart, "Charles::biteStart", [](Core *core) {
    if (!eng(core).charles.body_.bite(*core)) {
      psx::cpu::callOriginalToReturn(*core, kBiteStart, psx::cpu::ExecutionBudget::currentTurn(*core), "Charles::biteStart");
    }
  });
}

void Charles::dropOut() {
  joined_ = false;
  dropped_ = true;
  lucent::info("charles", "controller 2 drops out");
}

void Charles::spawn(Core &core) {
  const std::uint32_t node = eng(&core).spawn.dispatch({.cls_in = 3u, .type_in = 0u, .list = 0u});
  if (node == 0u) {
    return; // the area's pool is full; try again next frame
  }
  core.mem_w32(node + 0x1Cu, kHandler);
  core.mem_w8(node + 3u, 0u);
  core.mem_w8(node + 4u, kStateInit);
  if (arriving_) {
    placeAtEntry(core, node);
  } else {
    placeBeside(core, node);
  }
}

// Where the arrival placed Tomba (FUN_800783DC): the entry's record, or the saved position a card load or save point
// spawned him at, with its sector. 16.16 position words.
Charles::Spot Charles::entrySpot(Core &core) const {
  const std::uint32_t g = ActorTomba::G_ADDR;
  const std::uint32_t saved = DevWarp::kSavedPosition;
  Spot spot{};
  if (core.mem_r32(g + 0x2Cu) == core.mem_r32(saved) && core.mem_r32(g + 0x34u) == core.mem_r32(saved + 8u)) {
    for (std::uint32_t axis = 0; axis < 3u; ++axis) {
      spot.position[axis] = core.mem_r32(saved + axis * 4u);
    }
    spot.sector = core.mem_r8(DevWarp::kSavedSector);
    return spot;
  }
  const std::uint32_t record = AreaEntries::record(core, core.mem_r8(kAreaByte), core.mem_r8(kEntryByte));
  for (std::uint32_t axis = 0; axis < 3u; ++axis) {
    spot.position[axis] = static_cast<std::uint32_t>(s16(core, record + axis * 2u)) << 16;
  }
  spot.sector = static_cast<std::uint8_t>(core.mem_r16(record + 6u) & 0x7Fu);
  return spot;
}

// The spot is Tomba's until he has left it: the game's contact push would put Charles beside him wherever that is.
bool Charles::spotClear(Core &core, const Spot &spot) const {
  const std::uint32_t g = ActorTomba::G_ADDR;
  const double dx = s16(core, g + 0x2Eu) - static_cast<std::int16_t>(spot.position[0] >> 16);
  const double dz = s16(core, g + 0x36u) - static_cast<std::int16_t>(spot.position[2] >> 16);
  return std::sqrt(dx * dx + dz * dz) >= s16(core, g + kHitRadiusField) + kHitRadius;
}

// He comes in where Tomba came in, once Tomba has walked off it.
void Charles::placeAtEntry(Core &core, std::uint32_t node) {
  const Spot spot = entrySpot(core);
  core.mem_w32(node + 0x2Cu, spot.position[0]);
  core.mem_w32(node + 0x30u, standingOn(core, spot.position[1]));
  core.mem_w32(node + 0x34u, spot.position[2]);
  core.mem_w8(node + 0x2Au, spot.sector);
  core.mem_w8(node + 6u, kGrounded);
  core.mem_w16(node + 0x56u, core.mem_r16(ActorTomba::G_ADDR + 0x56u));
  core.mem_w16(node + 0x4Au, 0u);
  placePending_ = false;
  if (core.mem_r8(node + 4u) != kStateInit) {
    arriving_ = false;
    keepOnGround(core, node);
  }
}

// Beside Tomba, both hitboxes apart: along the camera's right axis on the side he faces away from, then the other
// side, then behind and ahead of him for a path the camera looks along; the first the terrain snap leaves apart.
void Charles::placeBeside(Core &core, std::uint32_t node) {
  const std::uint32_t g = ActorTomba::G_ADDR;
  const Trig &trig = trigOf(&core);
  const std::int32_t facing = s16(core, g + 0x56u);
  const std::uint32_t m = render::CameraLattice::kCameraMatrix;
  const double rx = s16(core, m);
  const double rz = s16(core, m + 4u);
  const double length = std::sqrt(rx * rx + rz * rz);
  placePending_ = length == 0.0; // no scene camera yet (a load): his next step places him
  if (placePending_) {
    return;
  }
  const double fx = trig.rcos(facing) / 4096.0; // facing is ratan2(-dz, dx)
  const double fz = -trig.rsin(facing) / 4096.0;
  const double away = fx * rx + fz * rz > 0.0 ? -1.0 : 1.0;
  const double gap = s16(core, g + kHitRadiusField) + kHitRadius;
  const bool snaps = core.mem_r8(node + 4u) != kStateInit;
  core.mem_w8(node + 6u, kGrounded);
  core.mem_w8(node + 0x2Au, core.mem_r8(g + 0x2Au));
  core.mem_w16(node + 0x56u, static_cast<std::uint16_t>(facing));
  core.mem_w16(node + 0x4Au, 0u);
  struct Direction {
    double x;
    double z;
  };
  const Direction directions[] = {
      {away * rx / length, away * rz / length}, {-away * rx / length, -away * rz / length}, {-fx, -fz}, {fx, fz}};
  for (const Direction &direction : directions) {
    core.mem_w32(node + 0x30u, standingOn(core, core.mem_r32(g + 0x30u)));
    for (const auto [axis, along] : {std::pair{0x2Cu, direction.x}, std::pair{0x34u, direction.z}}) {
      const auto step = static_cast<std::int32_t>(gap * along * 65536.0);
      core.mem_w32(node + axis, core.mem_r32(g + axis) + static_cast<std::uint32_t>(step));
    }
    if (!snaps) {
      return;
    }
    keepOnGround(core, node);
    const double dx = s16(core, node + 0x2Eu) - s16(core, g + 0x2Eu);
    const double dz = s16(core, node + 0x36u) - s16(core, g + 0x36u);
    if (std::sqrt(dx * dx + dz * dz) >= gap / 2.0) {
      return;
    }
  }
}

// FUN_8011C52C state 0, with the A02 script left out: nothing but the pad steers him.
void Charles::init(Core &core, std::uint32_t node) {
  Engine &engine = eng(&core);
  if (engine.graphicsBind.recordArrayInit(
          {.obj = node, .count = kParts, .sceneBase = kWindowModel, .tmpl = kWindowModel + templateOffset_}) != 0u) {
    return; // the record pool is short: recordArrayInit marked the node gone
  }
  core.mem_w8(node + 0xBu, 0x40u);
  // FUN_8011C52C writes 9; bit 3 keeps the pair pass (FUN_80112C0C) from moving him, so he runs as 1: a mover the
  // area's solid objects push out, never a collider. Kind 0 (+2) takes no kind-3 hurt switch.
  core.mem_w8(node + 0u, kMover);
  core.mem_w8(node + 2u, 0u);
  core.mem_w16(node + kHitRadiusField, static_cast<std::uint16_t>(kHitRadius));
  core.mem_w16(node + 0x82u, 0x154u);
  core.mem_w16(node + kFeetField, static_cast<std::uint16_t>(kFeet));
  core.mem_w16(node + 0x86u, 0xF0u);
  core.mem_w8(node + 0x2Bu, 0u);
  core.mem_w8(node + 0x29u, 0u);
  psx::cpu::callGuestNow(core, "Charles::init", kActorTableSet, node, 0xFFFFFFFFu, 0u);
  psx::cpu::callGuestNow(core, "Charles::init", kActorAnimSet, node, kAnimIdle, 0u);
  core.mem_w8(node + 0x7Bu, 0x29u);
  core.mem_w16(node + 0x58u, 0u);
  core.mem_w16(node + 0x54u, 0u);
  core.mem_w8(node + 4u, kStateRun);
  if (arriving_) {
    placeAtEntry(core, node); // with the terrain snap, now that he runs
  } else {
    placeBeside(core, node);
  }
  body_.seed(core, node);
}

// Where his scripts would move him: on sector runs Tomba's own modes move G2 (CharlesBody) and he follows it, playing
// the sequence it chose from his own poses.
void Charles::move(Core &core, std::uint32_t node) {
  if (!onSectors(core)) {
    steer(core, node);
    return;
  }
  switch (body_.step(core, node, held_)) {
  case CharlesBody::Step::kStill:
    psx::cpu::callGuestNow(core, "Charles::move", kActorAnimSelect, node, kAnimIdle, kBlend);
    return;
  case CharlesBody::Step::kLost:
    placeBeside(core, node); // a hazard or a fall: no penalty, back beside Tomba
    body_.seed(core, node);
    return;
  case CharlesBody::Step::kMoved:
    break;
  }
  // Water swims where the area's swim start takes him. A death floor, or water that does not swim: Tomba's own drowning
  // and void-out run from his frame tick, which G2 has not, so he is back beside Tomba with no penalty.
  const std::int16_t y = s16(core, node + 0x32u);
  if (psx::cpu::callGuestNowResult(core, "Charles::move", kFloorAt, node,
                                   static_cast<std::uint32_t>(static_cast<std::int32_t>(y))) != 0u &&
      y + kFeet >= s16(core, kFloorY) && hazardFloor(core.mem_r16(kFloorAttribute))) {
    const std::uint16_t attribute = core.mem_r16(kFloorAttribute);
    if (!WaterEntry::waterFloor(attribute) || !body_.swim(core, attribute, s16(core, kFloorY))) {
      placeBeside(core, node);
      body_.seed(core, node);
      return;
    }
  }
  psx::cpu::callGuestNow(core, "Charles::move", kActorAnimSelect, node, body_.sequence(core), kBlend);
}

// Where his scripts would move him: the d-pad walks him on the camera's axes, the collision grid keeps him on the
// path and the floor under him, Cross jumps as his freed jump does.
void Charles::steer(Core &core, std::uint32_t node) {
  const std::uint16_t held = held_;
  const int right = ((held & psx::input::kButtonRight) != 0u) - ((held & psx::input::kButtonLeft) != 0u);
  const int ahead = ((held & psx::input::kButtonUp) != 0u) - ((held & psx::input::kButtonDown) != 0u);
  const Trig &trig = trigOf(&core);
  const std::int32_t yaw = s16(core, kCameraYaw);
  std::int32_t dx = right * trig.rcos(yaw) - ahead * trig.rsin(yaw);
  std::int32_t dz = right * trig.rsin(yaw) + ahead * trig.rcos(yaw);
  if (right != 0 && ahead != 0) {
    dx = dx * 2896 / 4096;
    dz = dz * 2896 / 4096;
  }
  const bool walking = dx != 0 || dz != 0;
  const std::int32_t speed = kWalkSpeed;
  const std::int32_t step = speed >> 8; // a slope he walks down drops at most a stride a frame
  if (walking) {
    core.mem_w32(node + 0x2Cu, core.mem_r32(node + 0x2Cu) + ((dx * speed) >> 12) * 0x100);
    core.mem_w32(node + 0x34u, core.mem_r32(node + 0x34u) + ((dz * speed) >> 12) * 0x100);
    core.mem_w16(node + 0x56u, static_cast<std::uint16_t>(trig.ratan2(-dz, dx) & 0xFFF));
    keepOnGround(core, node);
  }

  const std::int32_t feet = s16(core, node + 0x32u) + kFeet;
  // Without sectors the floor is Tomba's.
  const std::int32_t floorY = s16(core, ActorTomba::G_ADDR + 0x32u) + s16(core, ActorTomba::G_ADDR + kTombaFeet);
  const auto standY = static_cast<std::uint32_t>(floorY - kFeet) << 16;
  if (core.mem_r8(node + 6u) == kGrounded) {
    if ((held & ~jumpHeld_ & psx::input::kButtonCross) != 0u) {
      core.mem_w8(node + 6u, kAirborne);
      core.mem_w16(node + 0x4Au, Airborne::launchSpeed(core, ActorTomba::G_ADDR));
      jumpFrames_ = 0;
      psx::cpu::callGuestNow(core, "Charles::steer", kActorAnimSelect, node, kAnimJump, kBlend);
    } else if (core.mem_r8(node + 0x29u) != 0u) {
      // the pair pass stood him on an object last frame
      psx::cpu::callGuestNow(core, "Charles::steer", kActorAnimSelect, node, walking ? kAnimWalk : kAnimIdle, kBlend);
    } else if (floorY - feet > step) {
      core.mem_w8(node + 6u, kAirborne); // walked off a ledge
      core.mem_w16(node + 0x4Au, 0u);
    } else {
      core.mem_w32(node + 0x30u, standY);
      psx::cpu::callGuestNow(core, "Charles::steer", kActorAnimSelect, node, walking ? kAnimWalk : kAnimIdle, kBlend);
    }
  }
  jumpHeld_ = held;
  if (core.mem_r8(node + 6u) == kAirborne) {
    const bool rising = s16(core, node + 0x4Au) < 0;
    const std::int16_t vy =
        static_cast<std::int16_t>(std::min<std::int32_t>(s16(core, node + 0x4Au) + Airborne::kGravity, kFallCap));
    core.mem_w16(node + 0x4Au, static_cast<std::uint16_t>(vy));
    core.mem_w32(node + 0x30u, core.mem_r32(node + 0x30u) + static_cast<std::uint32_t>(vy * 0x100));
    const bool onObject = vy > 0 && core.mem_r8(node + 0x29u) != 0u;
    if (onObject || (vy > 0 && s16(core, node + 0x32u) + kFeet >= floorY)) {
      if (!onObject) {
        core.mem_w32(node + 0x30u, standY);
      }
      core.mem_w16(node + 0x4Au, 0u);
      core.mem_w8(node + 6u, kGrounded);
      psx::cpu::callGuestNow(core, "Charles::steer", kActorAnimSelect, node, kAnimIdle, kBlend);
    } else if (rising) {
      releaseJump(core, node);
    }
  }
}

// FUN_80056E08 as Tomba's rise runs it: Cross held counts frames, let go early it brakes the rise.
void Charles::releaseJump(Core &core, std::uint32_t node) {
  if ((held_ & psx::input::kButtonCross) != 0u) {
    jumpFrames_ = static_cast<std::uint8_t>(std::min(jumpFrames_ + 1, 0xFE));
    return;
  }
  if (jumpFrames_ >= Airborne::kReleaseFrames) {
    return;
  }
  const auto braked = static_cast<std::int16_t>(core.mem_r16(node + 0x4Au) + Airborne::releaseBrake(core, jumpFrames_, false));
  core.mem_w16(node + 0x4Au, static_cast<std::uint16_t>(std::min<std::int16_t>(braked, 0)));
  jumpFrames_ = 0x10u;
}

Charles::View Charles::viewOf(Core &core, std::uint32_t node) const {
  psx::cpu::Gte &gte = core.gte();
  const std::uint32_t m = render::CameraLattice::kCameraMatrix;
  const double p[3] = {static_cast<double>(s16(core, node + 0x2Eu)),
                       static_cast<double>(s16(core, node + 0x32u)),
                       static_cast<double>(s16(core, node + 0x36u))};
  auto row = [&](std::uint32_t r) {
    double v = static_cast<std::int32_t>(core.mem_r32(kCameraTranslation + r * 4u));
    for (std::uint32_t col = 0; col < 3u; ++col) {
      v += s16(core, m + (r * 3u + col) * 2u) * p[col] / 4096.0;
    }
    return v;
  };
  return {.x = row(0u),
          .y = row(1u),
          .z = row(2u),
          .h = static_cast<double>(gte.readControl(psx::gte::kH) & 0xFFFFu),
          .ofx = static_cast<double>(static_cast<std::int32_t>(gte.readControl(psx::gte::kOfx))) / 65536.0,
          .ofy = static_cast<double>(static_cast<std::int32_t>(gte.readControl(psx::gte::kOfy))) / 65536.0};
}

// His origin projects inside the draw window (the wide canvas when wide), in front of the eye.
bool Charles::inView(Core &core, std::uint32_t node) const {
  const View v = viewOf(core, node);
  if (v.h == 0.0 || v.z < v.h / 2.0) {
    return false;
  }
  const psx::present::CullWindow window = wide_window::drawWindow(&core);
  const double sx = v.ofx + v.x * v.h / v.z;
  const double sy = v.ofy + v.y * v.h / v.z;
  return sx >= window.left && sx <= window.right && sy >= 0.0 && sy <= 2.0 * v.ofy;
}

// The camera stays Tomba's, so the screen edge holds Charles: his hitbox stays inside the draw window, moved along the
// camera's right axis, as the scene camera and the GTE project him. A step longer than his hitbox is no edge he walked
// into (a camera cut or re-place, a room swap): that is left to the placement.
bool Charles::holdOnScreen(Core &core, std::uint32_t node) {
  const View v = viewOf(core, node);
  if (v.h == 0.0 || v.z <= 0.0) {
    return false;
  }
  const psx::present::CullWindow window = wide_window::drawWindow(&core);
  const double radius = s16(core, node + kHitRadiusField);
  // The view x that puts his hitbox's edge on each side of the window.
  const double lo = (window.left - v.ofx) * v.z / v.h + radius;
  const double hi = (window.right - v.ofx) * v.z / v.h - radius;
  const double target = lo > hi ? (lo + hi) / 2.0 : std::clamp(v.x, lo, hi);
  const double shift = target - v.x;
  if (std::abs(shift) > radius) {
    return false;
  }
  const std::uint32_t m = render::CameraLattice::kCameraMatrix;
  const double rx = s16(core, m);
  const double rz = s16(core, m + 4u);
  const double flat = rx * rx + rz * rz;
  if (flat == 0.0) {
    return false;
  }
  // At an edge (within the error of the whole units the view reads) G2's run meets it as a wall, or the run would go
  // on into it and have to skid back out before he could turn.
  if (lo <= hi) {
    const double out = v.x >= hi - kEdgeReach ? 1.0 : v.x <= lo + kEdgeReach ? -1.0 : 0.0;
    if (out != 0.0) {
      body_.meetWall(core, out * rx, out * rz);
    }
  }
  if (shift == 0.0) {
    return true;
  }
  // Along the view's first row in x and z, scaled so view x moves by the shift; the floor keeps his height.
  for (const auto [axis, along] : {std::pair{0x2Cu, rx}, std::pair{0x34u, rz}}) {
    const std::int32_t step = static_cast<std::int32_t>(shift * along * 4096.0 / flat * 65536.0);
    core.mem_w32(node + axis, core.mem_r32(node + axis) + static_cast<std::uint32_t>(step));
  }
  keepOnGround(core, node);
  return true;
}

// After the camera has moved for the frame it draws: the edge holds him, and where it cannot (a camera cut, a fast
// pan, a room swap, a ledge above or below the view, a wall the terrain keeps him behind) he is put beside Tomba.
void Charles::keepInView(Core &core, std::uint32_t node) {
  const bool held = holdOnScreen(core, node);
  if (!held || !inView(core, node)) {
    placeBeside(core, node);
    body_.seed(core, node); // a swim, hold or junction turn ends where he left it
  }
  rend(&core)->mNodeXform.buildWithOffset(node);
}

// The camera distance that keeps his origin within kPullFit of the view's half extents at his depth, as a pull on
// top of the current one (moving the eye back along the view leaves his view x and y as they are).
double Charles::pullTarget(Core &core, std::uint32_t node) const {
  const View v = viewOf(core, node);
  if (v.h == 0.0 || v.z <= 0.0) {
    return pull_;
  }
  const psx::present::CullWindow window = wide_window::drawWindow(&core);
  const double halfX = std::min(window.right - v.ofx, v.ofx - window.left) * kPullFit;
  const double halfY = v.ofy * kPullFit;
  const double radius = s16(core, node + kHitRadiusField);
  const double needed = std::max((std::abs(v.x) + radius) / halfX, (std::abs(v.y) + kFeet) / halfY) * v.h;
  return pull_ + needed - v.z;
}

void Charles::beforeCamera(Core &core) {
  const std::uint32_t node = findNode(core);
  if (node == 0u || core.mem_r8(node + 4u) != kStateRun) {
    pull_ = 0.0;
    return;
  }
  distance_ = s16(core, kCameraDistance);
  const double most = -distance_ * kPullMost;
  const double target = std::clamp(pullTarget(core, node), 0.0, std::max(most, 0.0));
  pull_ += std::clamp((target - pull_) * kPullEase, -kPullStep, kPullStep);
  if (pull_ < 0.5) {
    pull_ = 0.0;
    return;
  }
  pulledDistance_ = static_cast<std::int16_t>(distance_ - static_cast<std::int32_t>(std::lround(pull_)));
  core.mem_w16(kCameraDistance, static_cast<std::uint16_t>(pulledDistance_));
  pulled_ = true;
}

void Charles::afterCamera(Core &core) {
  if (pulled_) {
    pulled_ = false;
    if (s16(core, kCameraDistance) == pulledDistance_) {
      core.mem_w16(kCameraDistance, static_cast<std::uint16_t>(distance_)); // else the area set a distance of its own
    }
  }
  const std::uint32_t node = findNode(core);
  if (node == 0u || !stepped_ || core.mem_r8(node + 4u) != kStateRun) {
    stepped_ = false;
    return;
  }
  stepped_ = false;
  keepInView(core, node);
}

void Charles::keepOnGround(Core &core, std::uint32_t node) {
  if (onSectors(core)) {
    eng(&core).collision.snapObjectToTerrain(node);
    return;
  }
  const std::uint8_t area = core.mem_r8(kAreaByte);
  for (const WallPush &push : kWallPushes) {
    if (push.area != area) {
      continue;
    }
    const std::uint8_t on = core.mem_r8(node + 0x29u);
    if (area == kArea7 && on >= 2u && on <= 3u) {
      return;
    }
    core.mem_w16(kWallProbe, 0u);
    core.mem_w16(kWallProbe + 2u, core.mem_r16(ActorTomba::G_ADDR + 0x62u)); // his node has no probe height of its own
    core.mem_w16(kWallProbe + 4u, 0u);
    psx::cpu::callGuestNow(core, "Charles::keepOnGround", push.fn, node + 0x2Cu, kWallProbe, 0u);
    return;
  }
}

// FUN_8011C52C state 1 and 3.
void Charles::tick(Core &core, std::uint32_t node) {
  Engine &engine = eng(&core);
  switch (core.mem_r8(node + 4u)) {
  case kStateInit:
    fillWindow(core);
    init(core, node);
    break;
  case kStateRun:
    core.mem_w8(node + 1u, 1u);
    engine.cull.enqueueQueueA(node);
    if (placePending_) {
      placeBeside(core, node);
    }
    move(core, node);
    stepped_ = true;
    engine.animTick(node);
    rend(&core)->mNodeXform.buildWithOffset(node);
    core.mem_w8(node + 0x29u, 0u);
    core.mem_w8(node + 0x2Bu, 0u);
    break;
  case kStateKnocked:
    // A weapon pass knocked him (Weapon_hitActor writes +0, +4..+6 and +0x2B on what it hits): he has no knocked
    // state, so he shrugs it off and runs on.
    core.mem_w8(node + 0u, kMover);
    core.mem_w8(node + 4u, kStateRun);
    core.mem_w8(node + 5u, 0u);
    core.mem_w8(node + 6u, kGrounded);
    core.mem_w8(node + 0x2Bu, 0u);
    break;
  case kStateGone:
    engine.spawn.despawn(node);
    break;
  default:
    break;
  }
}

} // namespace tomba::player

namespace tomba {

void beh_charles(Core *c) {
  eng(c).charles.tick(*c, c->r[4]);
}

} // namespace tomba

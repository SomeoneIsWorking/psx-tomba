// game/player/charles.cpp — Charles on controller 2; see charles.h and docs/plans/0064-charles-co-op.md.
#include "player/charles.h"

#include "core.h"
#include "disc_file.h"
#include "engine_types.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "guest_call.h"
#include "host_input.h"
#include "player/actor_tomba.h"
#include "render/render.h"

#include <lucent/log.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <span>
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
constexpr std::uint32_t kSpeedRows = 0x800A455Cu; // Tomba's {accel, step, cap, brake}; row 0 is his walk
constexpr std::uint32_t kFloorY = 0x1F8001A4u;    // Collision_floorAt's floor height

// Actor leaves, each as FUN_8011C52C and its sub-handlers call it.
constexpr std::uint32_t kActorTableSet = 0x800416A8u; // (node, -1, 0): resident sequence table + scene slot 4 poses
constexpr std::uint32_t kActorAnimSet = 0x80041718u;
constexpr std::uint32_t kActorAnimSelect = 0x80041768u;
constexpr std::uint32_t kFloorAt = 0x800489E4u; // (node, y): nonzero with a floor under the node

// Sequence ids in the resident table 0x80017FE8. The script mover FUN_8007101C walks a body on 0 (1 from afar,
// which leads into 0) and FUN_800707E0 stands it on 2 when it arrives; 0x58, his A02 init, is his captive pose.
constexpr std::uint32_t kAnimWalk = 0x00u;
constexpr std::uint32_t kAnimIdle = 0x02u;
constexpr std::uint32_t kAnimJump = 0x14u; // his freed jump's launch
constexpr std::uint32_t kBlend = 4u;

// FUN_8011C2A0's jump: launch speed and gravity per frame, 8.8 added to the 16.16 position.
constexpr std::int16_t kJumpSpeed = -0x2800;
constexpr std::int16_t kGravity = 0x380;

enum : std::uint8_t { kStateInit = 0, kStateRun = 1, kStateGone = 3 };
enum : std::uint8_t { kGrounded = 0, kAirborne = 1 };

std::int16_t s16(Core &core, std::uint32_t address) {
  return static_cast<std::int16_t>(core.mem_r16(address));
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
  if (templateOffset + kTemplateBytes > kWindowBytes) {
    lucent::error("charles", "model of {} bytes overflows the {}-byte window", model.size(), kWindowBytes);
    std::abort();
  }
  const std::span<std::uint8_t> window = core.mapTitleData(kWindowBytes);
  std::copy(model.begin(), model.end(), window.begin());
  std::copy(tmpl.begin(), tmpl.end(), window.begin() + templateOffset);
  templateOffset_ = templateOffset;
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
    joined_ = !joined_;
    lucent::info("charles", "controller 2 {}", joined_ ? "joins as Charles" : "drops out");
  }
  held_ = held;
  if (joined_ && node == 0u) {
    spawn(core);
  } else if (!joined_ && node != 0u) {
    eng(&core).spawn.despawn(node);
  }
}

void Charles::spawn(Core &core) {
  const std::uint32_t node = eng(&core).spawn.dispatch({.cls_in = 3u, .type_in = 0u, .list = 0u});
  if (node == 0u) {
    return; // the area's pool is full; try again next frame
  }
  const std::uint32_t g = ActorTomba::G_ADDR;
  core.mem_w32(node + 0x1Cu, kHandler);
  core.mem_w8(node + 3u, 0u);
  core.mem_w8(node + 4u, kStateInit);
  core.mem_w8(node + 6u, kGrounded);
  core.mem_w8(node + 0x2Au, core.mem_r8(g + 0x2Au));
  for (const std::uint32_t axis : {0x2Cu, 0x30u, 0x34u}) {
    core.mem_w32(node + axis, core.mem_r32(g + axis));
  }
  core.mem_w16(node + 0x56u, core.mem_r16(g + 0x56u));
  core.mem_w16(node + 0x4Au, 0u);
}

// FUN_8011C52C state 0, with the A02 script left out: nothing but the pad steers him.
void Charles::init(Core &core, std::uint32_t node) {
  Engine &engine = eng(&core);
  if (engine.graphicsBind.recordArrayInit(
          {.obj = node, .count = kParts, .sceneBase = kWindowModel, .tmpl = kWindowModel + templateOffset_}) != 0u) {
    return; // the record pool is short: recordArrayInit marked the node gone
  }
  core.mem_w8(node + 0xBu, 0x40u);
  core.mem_w8(node + 0u, 9u);
  core.mem_w16(node + 0x80u, 0xAAu);
  core.mem_w16(node + 0x82u, 0x154u);
  core.mem_w16(node + 0x84u, 0x80u);
  core.mem_w16(node + 0x86u, 0xF0u);
  core.mem_w8(node + 0x2Bu, 0u);
  core.mem_w8(node + 0x29u, 0u);
  psx::cpu::callGuestNow(core, "Charles::init", kActorTableSet, node, 0xFFFFFFFFu, 0u);
  psx::cpu::callGuestNow(core, "Charles::init", kActorAnimSet, node, kAnimIdle, 0u);
  core.mem_w8(node + 0x7Bu, 0x29u);
  core.mem_w16(node + 0x58u, 0u);
  core.mem_w16(node + 0x54u, 0u);
  core.mem_w8(node + 4u, kStateRun);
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
  const std::int32_t speed = s16(core, kSpeedRows + 4u);
  const std::int32_t step = speed >> 8; // a slope he walks down drops at most a stride a frame
  if (walking) {
    core.mem_w32(node + 0x2Cu, core.mem_r32(node + 0x2Cu) + ((dx * speed) >> 12) * 0x100);
    core.mem_w32(node + 0x34u, core.mem_r32(node + 0x34u) + ((dz * speed) >> 12) * 0x100);
    core.mem_w16(node + 0x56u, static_cast<std::uint16_t>(trig.ratan2(-dz, dx) & 0xFFF));
    eng(&core).collision.snapObjectToTerrain(node);
  }

  const std::int16_t y = s16(core, node + 0x32u);
  const bool floor =
      psx::cpu::callGuestNowResult(
          core, "Charles::steer", kFloorAt, node, static_cast<std::uint32_t>(static_cast<std::int32_t>(y))) != 0u;
  const std::int16_t floorY = floor ? s16(core, kFloorY) : y;
  if (core.mem_r8(node + 6u) == kGrounded) {
    if ((held & ~jumpHeld_ & psx::input::kButtonCross) != 0u) {
      core.mem_w8(node + 6u, kAirborne);
      core.mem_w16(node + 0x4Au, static_cast<std::uint16_t>(kJumpSpeed));
      psx::cpu::callGuestNow(core, "Charles::steer", kActorAnimSelect, node, kAnimJump, kBlend);
    } else if (floorY - y > step) {
      core.mem_w8(node + 6u, kAirborne); // walked off a ledge
      core.mem_w16(node + 0x4Au, 0u);
    } else {
      core.mem_w32(node + 0x30u, static_cast<std::uint32_t>(static_cast<std::int32_t>(floorY)) << 16);
      psx::cpu::callGuestNow(core, "Charles::steer", kActorAnimSelect, node, walking ? kAnimWalk : kAnimIdle, kBlend);
    }
  }
  jumpHeld_ = held;
  if (core.mem_r8(node + 6u) == kAirborne) {
    const std::int16_t vy = static_cast<std::int16_t>(s16(core, node + 0x4Au) + kGravity);
    core.mem_w16(node + 0x4Au, static_cast<std::uint16_t>(vy));
    core.mem_w32(node + 0x30u, core.mem_r32(node + 0x30u) + static_cast<std::uint32_t>(vy * 0x100));
    if (vy > 0 && floor && s16(core, node + 0x32u) >= floorY) {
      core.mem_w32(node + 0x30u, static_cast<std::uint32_t>(static_cast<std::int32_t>(floorY)) << 16);
      core.mem_w16(node + 0x4Au, 0u);
      core.mem_w8(node + 6u, kGrounded);
      psx::cpu::callGuestNow(core, "Charles::steer", kActorAnimSelect, node, kAnimIdle, kBlend);
    }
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
    steer(core, node);
    engine.animTick(node);
    rend(&core)->mNodeXform.buildWithOffset(node);
    core.mem_w8(node + 0x29u, 0u);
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

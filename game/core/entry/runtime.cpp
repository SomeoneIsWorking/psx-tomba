// game/core/entry/runtime.cpp — Tomba! 2's Runtime: boot sequence and override registration.
#include "entry/runtime.h"

#include "assets/title_art.h"
#include "cd/engine_cd.h"
#include "core.h"
#include "crt0_boot.h"
#include "debug/dev_warp.h"
#include "engine/engine.h"
#include "entry/main_handoff.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "frame/frame_driver.h"
#include "game.h"
#include "guest_call.h"
#include "input/controls.h"
#include "overrides/native_override_catalog.h"
#include "overrides/register_overrides.h"
#include "platform_hle.h"
#include "player/suit_abilities.h"
#include "render/guest_ordering_table.h"
#include "render/replay_clock.h"
#include "render/room_sides.h"
#include "resident_natives.h"
#include "sched/scheduler.h"
#include "sched/task_slot_layout.h"
#include "tomba2_menu_skin.h"
#include "ui/text_fonts.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <lucent/log.h>
#include <optional>
#include <string>

namespace tomba {

namespace {

constexpr std::uint32_t kGameMain = 0x80050B08u;
constexpr GuestAddressRange kResidentText{0x00010000u, 0x000BE800u};
constexpr std::uint32_t kChangeThread = 0x80080880u;
constexpr std::uint32_t kSpawnAndWait = 0x80044BD4u;
constexpr std::uint32_t kCdReady = 0x8008A96Cu;
constexpr std::uint32_t kCdDataSync = 0x8008B4B8u;
constexpr std::uint32_t kCdInitHandshake = 0x8008B2D8u; // waits on a controller-reset IRQ
constexpr std::uint32_t kDecDctInSync = 0x8009CAECu;
constexpr std::uint32_t kDecDctOutSync = 0x8009CB80u;
constexpr int kDisplayLines =
    224; // the letterbox bars sit flush to row 223; GP1(07) asks for as many from the first area on

constexpr psx::game::Crt0Image kCrt0{.entry = 0x800896E0u};

constexpr psx::gpu::GuestPacketPoolWindows kPacketPool{
    .representation = psx::gpu::GuestPacketPoolWindows::Representation::FixedBaseStride,
    .base = tomba::render::PacketPool::kBase,
    .stride = tomba::render::PacketPool::kStride,
};

constexpr psx::game::HostIdentity kHostIdentity{.userDataName = "tomba2"};

void changeThread(Core *core) {
  sched::taskScheduler(*core).yield(*core);
}

void spawnAndWait(Core *core) {
  sched::taskScheduler(*core).spawnAndWait({.fn = core->r[4], .p2 = core->r[5], .p3 = core->r[6], .flag = core->r[7]});
}

// CdReady(mode, result): the drive is always idle and its result buffer empty.
void cdReady(Core *core) {
  const std::uint32_t result = core->r[5];
  for (std::uint32_t index = 0; result != 0 && index < 8; ++index) {
    core->mem_w8(result + index, 0);
  }
  core->r[2] = 0;
}

void callGuest(Core &core, std::uint32_t address) {
  psx::cpu::callGuestNow(core, "Runtime::bootInit", address);
}

void callGuest(Core &core, std::uint32_t address, std::uint32_t a0) {
  psx::cpu::callGuestNow(core, "Runtime::bootInit", address, a0);
}

} // namespace

Runtime::Runtime()
    : vsync_({.entry = 0x80085900u}), libcd_({.command = 0x8008AC34u, .sync = 0x8008A6ECu}, {}, 0),
      libgpu_(kStockLibgpu), libgte_({.setGeomOffset = 0x800846D0u, .setGeomScreen = 0x800846F0u}),
      pad_({.slot0Buffer = 0x800BF4F8u, .slot1Buffer = 0x800BF51Au, .slotPointerTable = 0x0000AEC8u}) {}

void Runtime::startProgram(Core &core) {
  psx::game::Crt0Boot{kCrt0}.run(core);
  bootInit(core);
}

void Runtime::registerOverrides(Game &game) {
  native::NativeOverrideCatalog &natives = sessionOf(&game.core).nativeOverrides;
  // The host loaded the boot stub; its only job is the hand-off to MAIN.EXE.
  loadMainExecutable(game);
  vsync_.bind(game);
  libcd_.bind(game);
  libgpu_.bind(game);
  libgte_.bind(game);
  game.platform_hle.bindStock(kDecDctInSync, PlatformHle::completeImmediately);
  game.platform_hle.bindStock(kDecDctOutSync, PlatformHle::completeImmediately);
  game.platform_hle.bindStock(kCdDataSync, PlatformHle::completeImmediately);
  game.platform_hle.bindStock(kCdInitHandshake, PlatformHle::completeImmediately);
  game.platform_hle.bindStock(kCdReady, cdReady);
  installResidentNatives(natives);
  register_engine_overrides(game, natives);
  EngineCd::declareOverrides(natives);
  natives.declare(kChangeThread, "Scheduler::yield", changeThread);
  natives.declare(kSpawnAndWait, "Scheduler::spawnAndWait", spawnAndWait);
  bindLoadedResident(game.core);
}

// Only immediately after the resident load; an overlay supplies its own image declarations.
void Runtime::bindLoadedResident(Core &core) {
  const auto resident = core.imageCatalog().resolve(kGameMain);
  if (!resident) {
    lucent::error("tomba-native", "resident load did not establish the MAIN.EXE image");
    std::abort();
  }
  sessionOf(&core).nativeOverrides.bindResident(core, *resident, kResidentText);
}

std::unique_ptr<psx::game::TitleSessionState> Runtime::createSession(Game &game) {
  // The frame loop first asks for the lettering after the logos, half a second before a title whose movie is skipped.
  game.outlineText.prepare(game.playerMods.fonts(text_fonts::kFonts));
  return std::make_unique<Session>(game.core);
}

std::unique_ptr<psx::game::FrameDriver> Runtime::createFrameDriver(Game &game) {
  return std::make_unique<FrameDriver>(game);
}

void Runtime::deliverPad(Core &core, const psx::input::PadDelivery &delivery) {
  pad_.deliver(core, delivery);
}

std::uint32_t Runtime::padPorts() const {
  return ModSettings::charlesCoop() ? psx::input::kPadPorts : 1u;
}

psx::input::KeyLayout Runtime::keyLayout() const {
  return tomba::keyLayout();
}

psx::input::TouchLayout Runtime::touchLayout() const {
  return tomba::touchLayout();
}

std::optional<psx::gpu::PacketPoolExtent> Runtime::packetPool(Core &core) const {
  return kPacketPool.extent(core);
}

bool Runtime::interpolates() const {
  return true;
}

bool Runtime::sealedFrameIsCut(Core &core) const {
  return eng(&core).frameCut().isCut();
}

psx::present::ReplayFrame *Runtime::replayFrame(Core &core) {
  return &sessionOf(&core).drawReplay.frame();
}

psx::present::VisibleLines Runtime::visibleLines() const {
  return {.count = kDisplayLines};
}

psx::present::PresentationAspect AspectPolicy::presentationAspect(const Core &core) const {
  const auto *driver = core.game->frameDriverIf<FrameDriver>();
  if (driver == nullptr || !driver->pastBootPrefix()) {
    return psx::present::PresentationAspect::Standard4x3;
  }
  return psx::present::GuestWidescreenProjection::presentationAspect(core);
}

psx::present::PictureBeyondBuffer AspectPolicy::pictureBeyondBuffer(Core &core) const {
  psx::present::PictureBeyondBuffer beyond;
  beyond.view = render::RoomSides::reach(core);
  return beyond;
}

const psx::present::GuestWidescreenProjection *Runtime::guestWidescreenProjection() const {
  return &aspectPolicy_;
}

const psx::present::CropUiLayers *Runtime::cropUiLayers(Core &core) const {
  return &sessionOf(&core).cropLayers;
}

std::span<const psx::present::OutlineFont> Runtime::outlineFonts(Core & /*core*/) const {
  return text_fonts::kFonts;
}

const psx::present::OutlineGlyphs *Runtime::outlineGlyphs(Core &core) const {
  return &sessionOf(&core).cropLayers;
}

const psx::mods::ModelSlots *Runtime::modelSlots(Core & /*core*/) const {
  static const render::PlayerModelSlots slots;
  return &slots;
}

void Runtime::bootInit(Core &core) {
  Core *c = &core;
  lucent::info("native_boot", "FUN_80050b08: running init prefix");

  // Retail order: task0Bootstrap depends on the scheduler table and current-task writes between them.
  callGuest(core, 0x80089788u);
  callGuest(core, 0x80085B20u);
  // The guest CdInit busy-waits on a controller-reset IRQ; every disc read here is synchronous.
  sessionOf(c).cd.hleInit();
  callGuest(core, 0x80080BF0u, 3);
  callGuest(core, 0x80080D64u, 0);
  callGuest(core, 0x80080ED4u, 1);
  callGuest(core, 0x800865F0u, 0);
  eng(c).initFrameState(); // FUN_80050A0C
  eng(c).initDisplay();    // FUN_800509B4; projection H for camera init
  eng(c).initCamera();     // FUN_80050A80
  callGuest(core, 0x80096A70u);
  callGuest(core, 0x80099310u, 0x1010);
  callGuest(core, 0x800991B0u, 0x20000);
  callGuest(core, 0x800993A0u, 1);
  // CdControlB(Setmode) and its VSync settle waits are absent: reads are by LBA and guest VSync traps.
  eng(c).font.init(); // FUN_80075130
  callGuest(core, 0x8009C620u, 0);
  callGuest(core, 0x8001CC00u);
  eng(c).initSubsystems();                                                        // FUN_800520E0
  callGuest(core, 0x80051E00u);                                                   // scheduler table at 0x801FE000
  psx::cpu::callGuestNow(core, "Runtime::bootInit", 0x80051F14u, 0, 0x800499E8u); // task 0 at FUN_800499E8
  eng(c).cadence().installIncrementer();
  lucent::info("native_boot", "init prefix complete");

  // FUN_80051E60 would set the current task; task0Bootstrap needs it to name slot 0.
  c->mem_w32(sched::kCurrentTaskPointer, sched::kTaskTableBase);
  eng(c).task0Bootstrap(); // FUN_800499E8
  lucent::info("native_boot",
               "after FUN_800499e8: START.BIN count@0x80106228={} entry-word@0x8010649c=0x{:08X} "
               "(expect 0x27BDFE38); task0 state={} entry=0x{:08X}",
               c->mem_r32(0x80106228u),
               c->mem_r32(sched::kStageStartEntry),
               c->mem_r16(sched::kTaskTableBase + sched::kTaskState),
               c->mem_r32(sched::kTaskTableBase + sched::kTaskEntry));
  FrameDriver::enterLoop(core);
}

psx::game::TitleAudio *Runtime::audio(Core &core) const {
  return &sessionOf(&core).audio;
}

std::uint32_t Runtime::touchButtonsShown(Core &core) const {
  return tomba::touchButtonsShown(inv(&core));
}

// The pause menu and every page over the field close or go back with Circle.
psx::input::EscapeStep Runtime::escapeStep(Core &core) const {
  using psx::input::EscapeStep;
  if (!sessionOf(&core).bootCards.finished() || DevWarp::phase(core) != DevWarp::Phase::Running) {
    return {};
  }
  return core.mem_r8(render::kPageGate) != 0u ? EscapeStep::back(psx::input::kButtonCircle)
                                              : EscapeStep::pause(psx::input::kButtonStart);
}

bool Runtime::skippable(Core &core) const {
  return !sessionOf(&core).bootCards.finished();
}

bool Runtime::quickSaveReady(Core &core) const {
  return sessionOf(&core).scheduler.slotOnFiber() < 0 && DevWarp::phase(core) == DevWarp::Phase::Running;
}

bool Runtime::quickLoadReady(Core &core) const {
  const Session &session = sessionOf(&core);
  return session.bootCards.finished() && session.scheduler.slotOnFiber() < 0;
}

psx::state::NativeStatePort *Runtime::nativeState(Core &core) const {
  return &sessionOf(&core).titleState;
}

void Runtime::reportRun(Core &core) const {
  sessionOf(&core).groundClip.report();
  sessionOf(&core).farGround.report();
  sessionOf(&core).drawReplay.updateDraws().report();
}

std::span<const psx::game::TitleIntSetting> Runtime::titleIntSettings() const {
  return ModSettings::titleIntSettings();
}

bool Runtime::offersTitleSettingValue(Core &core, const psx::game::TitleIntSetting &setting, long value) const {
  const std::optional<SuitAction> action = ModSettings::actionOf(setting);
  return !action || value == kAsWorn || SuitAbilities::lent(core, *action, value);
}

const psx::ui::MenuSkin *Runtime::menuSkin() const {
  return &tomba2_menu::skin;
}

std::optional<psx::present::ArtScene> Runtime::panelArt(psx::cd::Disc &disc) const {
  return titleArt(disc);
}

const psx::game::HostIdentity *Runtime::hostIdentity() const {
  return &kHostIdentity;
}

} // namespace tomba

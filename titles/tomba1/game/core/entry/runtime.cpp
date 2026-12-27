#include "runtime.h"

#include "area_model_blocks.h"
#include "cd_native_startup.h"
#include "context.h"
#include "controls.h"
#include "core.h"
#include "crt0_boot.h"
#include "event_title.h"
#include "frame_driver.h"
#include "game.h"
#include "game_options.h"
#include "guest_task_slots.h"
#include "hud_anchor.h"
#include "loading_card.h"
#include "mesh_chunk.h"
#include "mesh_draw.h"
#include "native_boot.h"
#include "object_cull.h"
#include "options_menu.h"
#include "overlay_natives.h"
#include "packet_pool.h"
#include "platform_hle.h"
#include "screen_skip.h"
#include "sprite_parts.h"
#include "sync_native.h"
#include "title_continue.h"
#include "tomba1/game/assets/title_art.h"
#include "tomba1_menu_skin.h"

#include <cstdlib>
#include <cstring>
#include <lucent/log.h>

namespace tomba1 {

namespace {

constexpr psx::game::Crt0Image kCrt0{.entry = 0x8006B58Cu};
constexpr psx::game::HostIdentity kHostIdentity{.userDataName = "tomba1"};

// Passed because the title binds its own functions over CdControl, so psxport has no command entry to read them from.
constexpr psx::cd::StockCommandWorkArea kCdWorkArea{.lastPositionAddress = kCdLastPosition,
                                                    .lastModeAddress = kCdLastMode,
                                                    .lastCommandAddress = kCdLastCommand,
                                                    .statusAddress = kCdDriveStatus};

} // namespace

Runtime::Runtime()
    : vsync_({.entry = kVSyncEntry, .queryCounter = kVSyncQueryCounter}),
      libcd_({.read = kCdRead, .readSync = kCdReadSync}, kCdWorkArea, kCdReadyCallbackPointer),
      libgte_({.setGeomOffset = kSetGeomOffset, .setGeomScreen = kSetGeomScreen}),
      pad_({.slot0Buffer = 0x8009EB58u, .slot1Buffer = 0x8009EB7Au}) {}

void Runtime::startProgram(Core &core) {
  psx::game::Crt0Boot{kCrt0}.run(core);
  // The prefix creates the first task records, so the slots are reachable for it and no longer.
  const GuestTaskCreationScope creation(context(core).tasks);
  runNativeBootPrefix(core);
}

void Runtime::registerOverrides(Game &game) {
  vsync_.bind(game);
  libcd_.bind(game);
  libgte_.bind(game);
  bindTitleLibraryOwners(game);
  const InstallOverride install = installerFor(game.core);
  const bool installed =
      install(kTaskStartEntry, "GuestTaskSlots::startOverride", GuestTaskSlots::startOverride) &&
      install(kTaskYieldEntry, "GuestTaskSlots::yieldOverride", GuestTaskSlots::yieldOverride) &&
      install(kTaskRestartEntry, "GuestTaskSlots::restartOverride", GuestTaskSlots::restartOverride) &&
      install(kTaskExitEntry, "GuestTaskSlots::exitOverride", GuestTaskSlots::exitOverride) &&
      install(0x80061480u, "gpuTimeoutBeginOverride", gpuTimeoutBeginOverride) &&
      install(0x800614B4u, "gpuTimeoutExpiredOverride", gpuTimeoutExpiredOverride) &&
      install(kDmaCallbackEntry, "dmaCallbackOverride", dmaCallbackOverride) && installMeshDraw(install) &&
      installSpriteParts(install) && installHudAnchor(install) && installLoadingCard(install) &&
      installObjectCull(install) && installEventTitle(install) && installAreaModelBlocks(install) &&
      PacketPool::install(install) && TitleContinue::installResident(install) && OptionsMenu::installResident(install);
  if (!installed) {
    lucent::error("tomba1-runtime", "native override registration refused");
    std::abort();
  }
}

std::unique_ptr<psx::game::TitleSessionState> Runtime::createSession(Game &game) {
  return std::make_unique<Context>(game.core);
}

void Runtime::deliverPad(Core &core, const psx::input::PadDelivery &delivery) {
  pad_.deliver(core, delivery);
}

psx::input::PadPacket Runtime::padAnswer(Core &core, const psx::input::PadPacket &packet) {
  return context(core).padMode.packetFor(core, packet);
}

psx::input::KeyLayout Runtime::keyLayout() const {
  return tomba1::keyLayout();
}

psx::input::TouchLayout Runtime::touchLayout() const {
  return tomba1::touchLayout();
}

std::span<const psx::game::TitleIntSetting> Runtime::titleIntSettings() const {
  return GameOptions::settings();
}

const psx::ui::MenuSkin *Runtime::menuSkin() const {
  return &tomba1_menu::skin;
}

void Runtime::stockCdReadLanded(Core &core, const psx::cd::StockReadLanding &landing) {
  OverlayNatives::landed(core, landing);
}

psx::state::NativeStatePort *Runtime::nativeState(Core &core) const {
  return &context(core).titleState;
}

psx::input::EscapeStep Runtime::escapeStep(Core &core) const {
  using psx::input::EscapeStep;
  if (!TitleState::inField(core)) {
    return {};
  }
  return OptionsMenu::pauseOpen(core) ? EscapeStep::back(psx::input::kButtonCircle)
                                      : EscapeStep::pause(psx::input::kButtonStart);
}

bool Runtime::skippable(Core &core) const {
  return ScreenSkip::bootScreenUp(core);
}

bool Runtime::quickSaveReady(Core &core) const {
  return TitleState::inField(core);
}

bool Runtime::quickLoadReady(Core &core) const {
  return quickSaveReady(core) || OptionsMenu::onTitle(core);
}

std::unique_ptr<psx::game::FrameDriver> Runtime::createFrameDriver(Game &game) {
  return std::make_unique<FrameDriver>(game);
}

const psx::present::GuestWidescreenProjection *Runtime::guestWidescreenProjection() const {
  return &widescreenPolicy_;
}

std::optional<psx::present::ArtScene> Runtime::panelArt(psx::cd::Disc &disc) const {
  return titleArt(disc);
}

const psx::game::HostIdentity *Runtime::hostIdentity() const {
  return &kHostIdentity;
}

// Every screen, movies included, scans 224 lines from GP1(07), 8 below the television's first.
psx::present::VisibleLines Runtime::visibleLines() const {
  return {.top = 8, .count = MeshChunk::kGuestRows};
}

} // namespace tomba1

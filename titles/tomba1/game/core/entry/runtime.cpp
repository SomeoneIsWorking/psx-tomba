#include "runtime.h"

#include "area_model_blocks.h"
#include "backdrop_ring.h"
#include "button_page.h"
#include "cd_native_startup.h"
#include "context.h"
#include "controls.h"
#include "core.h"
#include "crt0_boot.h"
#include "event_title.h"
#include "frame_driver.h"
#include "game.h"
#include "guest_code_module.h"
#include "guest_task_slots.h"
#include "hud_anchor.h"
#include "loading_card.h"
#include "mesh_chunk.h"
#include "mesh_draw.h"
#include "native_boot.h"
#include "native_dispatch.h"
#include "object_cull.h"
#include "overhead_room.h"
#include "overlay_sprite_groups.h"
#include "platform_hle.h"
#include "save_pages.h"
#include "sprite_parts.h"
#include "sync_native.h"
#include "title_continue.h"
#include "tomba1/game/assets/title_art.h"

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

// Where the load-list walker 0x80021D70 places a type-0xF0 entry: the code module resident code
// calls into (jal 0x800E7D5C from 0x80019A7C and 0x80019A94).
constexpr std::uint32_t kCodeModuleBase = 0x800E7388u;

// Binds a native function at an address under the image that owns it now.
InstallOverride installerFor(Core &core) {
  return [&core](std::uint32_t address, std::string_view name, psx::cpu::NativeFunction function) {
    const auto identity = core.imageCatalog().resolve(address);
    if (!identity) {
      lucent::error("tomba1-runtime", "cannot bind '{}' at ambiguous guest address 0x{:08X}", name, address);
      return false;
    }
    return core.nativeDispatcher().install({{*identity, address}, name, function});
  };
}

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
      TitleContinue::installResident(install);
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

void Runtime::stockCdReadLanded(Core &core, const psx::cd::StockReadLanding &landing) {
  if (landing.destination != kCodeModuleBase) {
    return;
  }
  const auto content = psx::code_module::publishStockReadLanding(core, landing);
  if (content && !(installOverlaySpriteGroups(installerFor(core), content->identity) &&
                   BackdropRing::install(installerFor(core), content->identity) &&
                   OverheadRoom::install(installerFor(core), content->identity) &&
                   SavePages::installOverlay(installerFor(core), content->identity) &&
                   ButtonPage::installOverlay(installerFor(core), content->identity) &&
                   TitleContinue::installOverlay(installerFor(core), content->identity))) {
    lucent::error("tomba1-runtime", "overlay override registration refused for SHA-256 {}", content->hex);
    std::abort();
  }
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

// Every screen, movies included, scans 224 lines from GP1(07) inside the 240-line window; the picture fills the frame.
int Runtime::displayHeight() const {
  return MeshChunk::kGuestRows;
}

} // namespace tomba1

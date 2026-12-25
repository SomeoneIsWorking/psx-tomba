#include "overlay_natives.h"

#include "backdrop_ring.h"
#include "core.h"
#include "guest_code_module.h"
#include "native_dispatch.h"
#include "overhead_room.h"
#include "overlay_sprite_groups.h"
#include "save_pages.h"
#include "title_continue.h"

#include <cstdlib>
#include <lucent/log.h>

namespace tomba1 {
namespace {

// Where the load-list walker 0x80021D70 places a type-0xF0 entry: the code module resident code
// calls into (jal 0x800E7D5C from 0x80019A7C and 0x80019A94).
constexpr std::uint32_t kCodeModuleBase = 0x800E7388u;

// Not named bind: with a std::function argument, an unqualified bind(...) is std::bind.
void installNatives(const InstallOverride &install, std::uint64_t content) {
  if (!installOverlaySpriteGroups(install, content) || !BackdropRing::install(install, content) ||
      !OverheadRoom::install(install, content) || !SavePages::installOverlay(install, content) ||
      !TitleContinue::installOverlay(install, content)) {
    lucent::error("tomba1-runtime", "overlay override registration refused for content {:016X}", content);
    std::abort();
  }
}

} // namespace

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

void OverlayNatives::landed(Core &core, const psx::cd::StockReadLanding &landing) {
  if (landing.destination != kCodeModuleBase) {
    return;
  }
  if (const auto content = psx::code_module::publishStockReadLanding(core, landing)) {
    installNatives(installerFor(core), content->identity);
  }
}

void OverlayNatives::adoptRestored(Core &core) {
  const auto identity = core.imageCatalog().resolve(kCodeModuleBase);
  if (!identity) {
    return;
  }
  if (const auto image = core.imageCatalog().describe(*identity)) {
    // A state of the module that is loaded now keeps its image, natives included.
    const InstallOverride install = installerFor(core);
    installNatives(
        [&](std::uint32_t address, std::string_view name, psx::cpu::NativeFunction function) {
          core.nativeDispatcher().remove({*identity, address});
          return install(address, name, function);
        },
        image->contentIdentity);
  }
}

} // namespace tomba1

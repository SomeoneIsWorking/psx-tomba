#include "card_pages.h"

#include "core.h"
#include "overlay_images.h"

namespace tomba1 {
namespace {

constexpr std::uint32_t kCodeSlot = 0x800E7388u;

} // namespace

bool cardPageShown(Core &core) {
  const auto image = core.imageCatalog().resolve(kCodeSlot);
  const auto description = image ? core.imageCatalog().describe(*image) : std::nullopt;
  return description && description->contentIdentity == kCardPagesOverlay;
}

} // namespace tomba1

#include "painted_room.h"

#include "card_pages.h"
#include "context.h"
#include "core.h"
#include "mesh_chunk.h"
#include "overhead_room.h"
#include "overlay_images.h"

#include <algorithm>
#include <array>
#include <climits>
#include <optional>

namespace tomba1 {
namespace {

using psx::present::HorizontalMargins;
using psx::present::PictureBeyondBuffer;

// Where the area overlays load.
constexpr std::uint32_t kOverlayBase = 0x800E7388u;
// The 2D pool the resident walker 0x8004DD64 draws: ten 0x6C-byte slots, dispatched on their kind (e+0xA).
constexpr std::uint32_t kPool = 0x800A3D08u;
constexpr std::uint32_t kPoolSlots = 10u;
constexpr std::uint32_t kSlotBytes = 0x6Cu;

// Kind 3: an overhead room's map (OverheadRoom), drawn while e+0x6B is set by 0x800EBA58 while bit 1 is set and by
// 0x800EA3A4 otherwise.
constexpr std::uint8_t kTablePicture = 3u;
constexpr std::uint32_t kDrawerSelect = 0x800A539Au;
constexpr std::uint32_t kSelectedDrawer = 0x800EBA58u;
constexpr std::uint32_t kDefaultDrawer = 0x800EA3A4u;

// Kind 2: the resident 0x8004E244 emits 0x12-byte rows (tpage, x, y, u, v, w, h, ...) at (e+0x12, e+0x16) from the
// list 0x8007EBEC names by e+3, up to a 0x7FFF tpage.
constexpr std::uint8_t kListPicture = 2u;
constexpr std::uint32_t kPictureLists = 0x8007EBECu;
constexpr std::uint32_t kListRowBytes = 0x12u;
constexpr std::uint16_t kListEnd = 0x7FFFu;
// The room model's blocks drawn this frame; a painted room has none.
constexpr std::uint32_t kModelBlocks = 0x800B00FBu;

struct MapSource {
  std::uint64_t overlay = 0;
  std::uint32_t drawer = 0;
};

constexpr std::array kMapSources{
    MapSource{.overlay = kAreaTwoOverlay, .drawer = kDefaultDrawer},
    MapSource{.overlay = kAreaFiveOverlay, .drawer = kSelectedDrawer},
};

bool overheadOverlay(Core &core) {
  const auto image = core.imageCatalog().resolve(kOverlayBase);
  const auto description = image ? core.imageCatalog().describe(*image) : std::nullopt;
  if (!description) {
    return false;
  }
  const std::uint32_t drawer = (core.mem_r8(kDrawerSelect) & 2u) != 0u ? kSelectedDrawer : kDefaultDrawer;
  return std::any_of(kMapSources.begin(), kMapSources.end(), [&](const MapSource &source) {
    return source.overlay == description->contentIdentity && source.drawer == drawer;
  });
}

// The picture the walker drew this frame: active, running (e+4 1), placed in the draw list (e+1), of the kind.
std::optional<std::uint32_t> pictureEntity(Core &core, std::uint8_t kind) {
  for (std::uint32_t slot = 0; slot < kPoolSlots; ++slot) {
    const std::uint32_t entity = kPool + slot * kSlotBytes;
    if (core.mem_r8(entity) != 0u && core.mem_r8(entity + 1u) != 0u && core.mem_r8(entity + 4u) == 1u &&
        core.mem_r8(entity + 0x0Au) == kind && (kind != kTablePicture || core.mem_r8(entity + 0x6Bu) != 0u)) {
      return entity;
    }
  }
  return std::nullopt;
}

struct Columns {
  std::int32_t left = INT_MAX;
  std::int32_t right = INT_MIN;

  void add(std::int32_t x, std::int32_t width) {
    left = std::min(left, x);
    right = std::max(right, x + width);
  }
};

std::int32_t s16(std::uint16_t value) {
  return static_cast<std::int16_t>(value);
}

Columns listColumns(Core &core, std::uint32_t entity) {
  const std::int32_t origin = s16(core.mem_r16(entity + 0x12u));
  Columns columns;
  for (std::uint32_t row = core.mem_r32(kPictureLists + core.mem_r8(entity + 3u) * 4u); core.mem_r16(row) != kListEnd;
       row += kListRowBytes) {
    columns.add(origin + s16(core.mem_r16(row + 2u)), s16(core.mem_r16(row + 8u)));
  }
  return columns;
}

} // namespace

PictureBeyondBuffer PaintedRoomProjection::pictureBeyondBuffer(Core &core) const {
  if (cardPageShown(core)) {
    PictureBeyondBuffer beyond;
    beyond.picture = HorizontalMargins{0, 0};
    return beyond;
  }
  std::optional<Columns> columns;
  if (overheadOverlay(core)) {
    if (const auto entity = pictureEntity(core, kTablePicture)) {
      if (const auto map = OverheadRoom::mapColumns(core, *entity)) {
        columns = Columns{map->left, map->right};
      }
    }
  } else if (core.mem_r8(kModelBlocks) != 0u) {
    PictureBeyondBuffer beyond;
    beyond.view = context(core).roomView.reach(core);
    beyond.picture = beyond.view;
    return beyond;
  } else {
    if (const auto entity = pictureEntity(core, kListPicture)) {
      columns = listColumns(core, *entity);
    }
  }
  if (!columns || columns->left > columns->right) {
    return {};
  }
  // The view stops at the picture's edges, so near one it reaches further on the other side.
  PictureBeyondBuffer beyond;
  beyond.picture = HorizontalMargins{-columns->left, columns->right - MeshChunk::kGuestWidth};
  beyond.view = beyond.picture;
  return beyond;
}

} // namespace tomba1

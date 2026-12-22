#include "overhead_room.h"

#include "core.h"
#include "gte_registers.h"
#include "guest_signed.h"
#include "guest_widescreen_projection.h"
#include "overlay_images.h"
#include "packet_pool.h"
#include "r3000.h"
#include "resumable_guest_call.h"
#include "section_camera.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace tomba1 {
namespace {

using psx::cpu::kA0;
using psx::cpu::kRa;

// The flip 0x80016940 draws the table from its last entry.
constexpr std::uint32_t kOrderingTable = 0x1F8001E0u;
constexpr std::uint32_t kWalkStart = 0xC9Cu;
constexpr std::int32_t kPictureColumns = 320;

// The map: its width in 32-pixel tiles, its 8-bit pixels in rows of whole tiles, its TIM (whose image block names the
// picture's own width in halfwords), and the tile at the VRAM window's top left.
constexpr std::uint32_t kWidthTiles = 0x800A39DCu;
constexpr std::uint32_t kTim = 0x800A39E0u;
constexpr std::uint32_t kPixels = 0x800A39E4u;
constexpr std::uint32_t kTimWidth = 0x21Cu;
constexpr std::uint32_t kFirstTile = 0x800B0680u;
constexpr std::int32_t kTile = 32;
// The window is copied as 256 columns, then 128, of 256 rows each.
constexpr std::int32_t kFirstColumns = 256;
constexpr std::int32_t kSecondColumns = 128;
constexpr std::int32_t kWindowColumns = kFirstColumns + kSecondColumns;
constexpr std::int32_t kWindowRows = 256;

// The entity: its layer's x record pointer, and a sprite's x.
constexpr std::uint32_t kXRecord = 0x40u;
constexpr std::uint32_t kX = 0x12u;
// A window right of the picture's edge is drawn a tile further left.
constexpr std::int32_t kOriginInset = 0x20;
constexpr std::uint32_t kCameraX = 0x1F800176u;

// The drawer's packets: a draw mode, then each sprite with its own draw mode after it, linked so that the last one
// written is drawn first.
constexpr std::uint32_t kDrawModeBytes = 0x0Cu;
constexpr std::uint32_t kSpriteBytes = 0x14u;
constexpr std::uint32_t kMapBytes = kDrawModeBytes + 2u * (kSpriteBytes + kDrawModeBytes);
constexpr std::uint32_t kSecondSprite = kDrawModeBytes + kSpriteBytes + kDrawModeBytes;
constexpr std::uint32_t kSecondMode = kSecondSprite + kSpriteBytes;

// A sprite whose anchor lies this far inside the picture is drawn whole by the guest's own 320-column test.
constexpr std::int32_t kSpriteReach = 96;

struct Overlay {
  std::uint64_t content = 0;
  std::uint32_t map = 0;
  std::uint32_t sprite = 0;
  std::uint32_t rotated = 0;
};
constexpr std::array kOverlays{
    Overlay{.content = kAreaTwoOverlay, .map = 0x800EA3A4u, .sprite = 0x800E9EB8u, .rotated = 0x800E9484u},
    Overlay{.content = kAreaFiveOverlay, .map = 0x800EBA58u, .sprite = 0x800EB490u, .rotated = 0x800EAA5Cu},
};

std::uint32_t root(Core &c) {
  return c.mem_r32(kOrderingTable) + kWalkStart;
}

std::int32_t windowOrigin(Core &c, std::uint32_t entity) {
  const std::int32_t x = static_cast<std::int16_t>(c.mem_r16(c.mem_r32(entity + kXRecord) + 2u));
  return x > 0 ? x - kOriginInset : x;
}

// The second sprite's place in VRAM, where every strip beside the window is loaded for its own draw.
struct StripTexture {
  std::uint32_t x = 0; // halfwords
  std::uint32_t y = 0;
  std::uint32_t mode = 0;
  std::array<std::uint32_t, 4> sprite{};
};

StripTexture stripTexture(Core &c, std::uint32_t packets) {
  StripTexture strip;
  strip.mode = c.mem_r32(packets + kSecondMode + 4u);
  for (std::uint32_t word = 0; word < strip.sprite.size(); ++word) {
    strip.sprite[word] = c.mem_r32(packets + kSecondSprite + 4u + word * 4u);
  }
  const std::uint32_t uv = strip.sprite[2];
  strip.x = (strip.mode & 0xFu) * 64u + (uv & 0xFFu) / 2u;
  strip.y = ((strip.mode >> 4u) & 1u) * 256u + ((uv >> 8u) & 0xFFu);
  return strip;
}

// GP0 A0: the map's `columns` from `column`, the window's rows, into the strip texture.
std::vector<std::uint32_t> loadStrip(Core &c, const StripTexture &strip, std::int32_t column, std::int32_t columns) {
  const std::uint32_t width = c.mem_r16(kWidthTiles);
  const std::uint32_t rowBytes = width * static_cast<std::uint32_t>(kTile);
  const std::uint32_t topRow = c.mem_r16(kFirstTile) / width * static_cast<std::uint32_t>(kTile);
  const auto bytes = static_cast<std::uint32_t>(columns);
  std::vector<std::uint32_t> words{0xA0000000u, (strip.y << 16u) | strip.x, (kWindowRows << 16u) | (bytes / 2u)};
  words.reserve(words.size() + static_cast<std::size_t>(kWindowRows) * bytes / 4u);
  std::uint32_t at = c.mem_r32(kPixels) + topRow * rowBytes + static_cast<std::uint32_t>(column);
  for (std::int32_t row = 0; row < kWindowRows; ++row, at += rowBytes) {
    for (std::uint32_t offset = 0; offset < bytes; offset += 4u) {
      words.push_back(c.mem_r32(at + offset));
    }
  }
  return words;
}

// overheadDrawMapLayers (entity): the guest's window, then the map's columns on either side of it as far as the canvas
// reaches, each strip loaded over the window's second part, drawn and, at the end, the second part put back. All of it
// runs ahead of the guest's own two sprites.
template <std::size_t Index> void drawMap(Core *core) {
  Core &c = *core;
  const std::uint32_t entity = c.r[kA0];
  const std::uint32_t packets = c.mem_r32(PacketPool::kCursor);
  psx::cpu::callOriginalResumingToReturn(c, "OverheadRoom::drawMap", kOverlays[Index].map, c.r[kRa]);
  if (c.mem_r32(PacketPool::kCursor) != packets + kMapBytes) {
    return;
  }
  const psx::present::HorizontalMargins edges = psx::present::frameWindows(c).drawn;
  const auto map = OverheadRoom::mapColumns(c, entity);
  if (edges.total() == 0 || !map) {
    return;
  }
  const std::int32_t windowLeft = windowOrigin(c, entity);
  const std::int32_t tilesLeft = map->left;
  const StripTexture strip = stripTexture(c, packets);
  const std::uint32_t node = packets + kSecondMode;
  bool drawn = false;
  const auto drawStrip = [&](std::int32_t left, std::int32_t columns) {
    c.hostPackets.insertBefore(c, root(c), node, loadStrip(c, strip, left - tilesLeft, columns));
    std::array<std::uint32_t, 5> words{strip.mode, strip.sprite[0], strip.sprite[1], strip.sprite[2], strip.sprite[3]};
    words[2] = (words[2] & 0xFFFF0000u) | (static_cast<std::uint32_t>(left) & 0xFFFFu);
    words[4] = (words[4] & 0xFFFF0000u) | static_cast<std::uint32_t>(columns);
    c.hostPackets.insertBefore(c, root(c), node, words);
    drawn = true;
  };
  const std::int32_t from = std::max(map->left, -edges.left);
  const std::int32_t to = std::min(map->right, kPictureColumns + edges.right);
  for (std::int32_t right = windowLeft; right > from; right -= kSecondColumns) {
    const std::int32_t left = std::max(right - kSecondColumns, tilesLeft);
    drawStrip(left, right - left);
  }
  for (std::int32_t left = windowLeft + kWindowColumns; left < to; left += kSecondColumns) {
    drawStrip(left, std::min(kSecondColumns, (map->right - left + kTile - 1) / kTile * kTile));
  }
  if (drawn) {
    c.hostPackets.insertBefore(
        c, root(c), node, loadStrip(c, strip, windowLeft + kFirstColumns - tilesLeft, kSecondColumns));
  }
}

// A sprite drawer (entity): it drops each part wholly outside columns 0..320. An entity near or past that is projected
// at the picture's centre and its packets moved back by the columns it was moved.
void drawSpriteAt(Core &c, std::uint32_t entry) {
  const std::int32_t x = static_cast<std::int16_t>(c.mem_r16(c.r[kA0] + kX) - c.mem_r16(kCameraX));
  const bool inside = x >= kSpriteReach && x < kPictureColumns - kSpriteReach;
  if (inside || psx::present::frameWindows(c).drawn.total() == 0) {
    psx::cpu::callOriginalResumingToReturn(c, "OverheadRoom::drawSprite", entry, c.r[kRa]);
    return;
  }
  const std::int32_t shift = x - kPictureColumns / 2;
  const std::uint32_t first = c.mem_r32(PacketPool::kCursor);
  const std::uint32_t offset = c.gte().readControl(psx::gte::kOfx);
  c.gte().writeControl(psx::gte::kOfx, offset - (static_cast<std::uint32_t>(shift) << 16u));
  psx::cpu::callOriginalResumingToReturn(c, "OverheadRoom::drawSprite", entry, c.r[kRa]);
  c.gte().writeControl(psx::gte::kOfx, offset);
  const std::uint32_t end = c.mem_r32(PacketPool::kCursor);
  for (std::uint32_t packet = first; packet < end; packet += ((c.mem_r32(packet) >> 24u) + 1u) * 4u) {
    c.hostPackets.moveX(c, root(c), packet, shift);
  }
}

template <std::size_t Index> void drawSprite(Core *core) {
  drawSpriteAt(*core, kOverlays[Index].sprite);
}

template <std::size_t Index> void drawRotatedSprite(Core *core) {
  drawSpriteAt(*core, kOverlays[Index].rotated);
}

template <std::size_t Index> bool installOverlay(const InstallOverride &install) {
  return install(kOverlays[Index].map, "OverheadRoom::drawMap", drawMap<Index>) &&
         install(kOverlays[Index].sprite, "OverheadRoom::drawSprite", drawSprite<Index>) &&
         install(kOverlays[Index].rotated, "OverheadRoom::drawRotatedSprite", drawRotatedSprite<Index>);
}

template <std::size_t... Index>
bool installContent(const InstallOverride &install, std::uint64_t content, std::index_sequence<Index...>) {
  return ((kOverlays[Index].content != content || installOverlay<Index>(install)) && ...);
}

} // namespace

bool OverheadRoom::install(const InstallOverride &install, std::uint64_t content) {
  return installContent(install, content, std::make_index_sequence<kOverlays.size()>{});
}

std::optional<OverheadRoom::Columns> OverheadRoom::mapColumns(Core &core, std::uint32_t entity) {
  const std::int32_t tiles = core.mem_r16(kWidthTiles);
  if (tiles == 0) {
    return std::nullopt;
  }
  const std::int32_t left = windowOrigin(core, entity) - core.mem_r16(kFirstTile) % tiles * kTile;
  const std::int32_t columns = core.mem_r16(core.mem_r32(kTim) + kTimWidth) * 2;
  // The map's data can end in black columns; the picture ends where the camera's right limit puts the 4:3 edge.
  const std::int32_t centre = static_cast<std::int16_t>(core.mem_r16(kCameraX)) + kPictureColumns / 2;
  const std::int32_t travel = SectionCamera::current(core).maxX - centre;
  const std::int32_t pictureEnd = kPictureColumns + std::max(travel, 0);
  return Columns{left, std::min({left + columns, left + tiles * kTile, pictureEnd})};
}

} // namespace tomba1

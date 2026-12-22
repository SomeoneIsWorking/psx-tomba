#include "scene/card_page_pattern.h"

#include "card_browser.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "native_dispatch.h"
#include "render/guest_ordering_table.h"
#include "render/wide_window.h"
#include "ui/ui_sprite.h"

#include <array>
#include <cstdint>

namespace tomba::scene {
namespace {

constexpr std::uint32_t kPageHeader = 0x8018D418u;
// The sprite definition its pattern is stamped from, seven across from x 0 and 48 columns wide each: 0xEE on the load
// page, 0xEF on the save page (browser +0x3C bit 0).
constexpr std::uint32_t kLoadPattern = 0xEEu;
constexpr std::uint32_t kModeFlags = 0x3Cu;
constexpr int kSpan = 7 * 48;

// The guest's sprite definitions: MAIN's table of pointers to an index each, and the bank the index picks an entry of
// (s16 piece count, s16 offset of its first piece).
constexpr std::uint32_t kDefinitions = 0x80017334u;
constexpr std::uint32_t kBank = 0x800ECF58u;

// The packet's words, after its tag, by their place in UiSprite's packet.
constexpr std::uint32_t kCommand = 4u;
constexpr std::uint32_t kTexel = 12u; // v << 8 | u, CLUT
constexpr std::uint32_t kExtent = 16u;
constexpr std::size_t kWords = (UiSprite::kSpriteBytes / 4u) - 1u;

std::uint32_t patternClut(Core &c, std::uint32_t definition) {
  const std::uint32_t bank = c.mem_r32(kBank);
  const std::uint32_t entry =
      bank + static_cast<std::uint32_t>(c.mem_r16s(c.mem_r32(kDefinitions + (definition * 4u))) * 4);
  return c.mem_r32(bank + static_cast<std::uint32_t>(c.mem_r16s(entry + 2u))) >> 16;
}

} // namespace

void CardPagePattern::draw(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  const std::uint32_t first = render::PacketPool(c).cursor();
  psx::cpu::callOriginalToReturn(c, kPageHeader, psx::cpu::ExecutionBudget::currentTurn(c), "CardPagePattern::draw");
  const psx::present::CullWindow window = wide_window::drawWindow(core);
  if (window.left >= 0 && window.right <= kSpan) {
    return;
  }
  const std::uint32_t clut = patternClut(c, kLoadPattern + (c.mem_r8(browser + kModeFlags) & 1u));
  const std::uint32_t root = render::OrderingTable::active(c).slot(render::OrderingTable::kFarthestBucket);
  const std::uint32_t end = render::PacketPool(c).cursor();
  for (std::uint32_t packet = first; packet < end; packet += 4u + ((c.mem_r32(packet) >> 24) * 4u)) {
    const std::uint32_t command = c.mem_r32(packet + kCommand) >> 24;
    if ((command & 0xFCu) != 0x64u || (c.mem_r32(packet + kTexel) >> 16) != clut) {
      continue;
    }
    const int x = c.mem_r16s(packet + UiSprite::kSpriteVertex);
    const int width = c.mem_r16(packet + kExtent);
    for (const int shift : {-kSpan, kSpan}) {
      if (x + shift + width <= window.left || x + shift >= window.right) {
        continue;
      }
      std::array<std::uint32_t, kWords> words{};
      for (std::size_t word = 0; word < kWords; ++word) {
        words.at(word) = c.mem_r32(packet + kCommand + (static_cast<std::uint32_t>(word) * 4u));
      }
      words[1] = (words[1] & 0xFFFF0000u) | static_cast<std::uint16_t>(x + shift);
      c.hostPackets.insertBefore(c, root, packet, words);
    }
  }
}

void CardPagePattern::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("CRD", kPageHeader, "CardPagePattern::draw", draw);
}

} // namespace tomba::scene

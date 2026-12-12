#include "ui/arabic_patch.h"

#include "core.h"

#include <array>
#include <cstdint>
#include <span>

namespace tomba::arabic_patch {
namespace {
bool gActive = false;
} // namespace

bool active() {
  return gActive;
}

void set(bool arabic) {
  gActive = arabic;
}

namespace {

bool bytesAre(Core &core, std::uint32_t at, std::span<const std::uint8_t> bytes) {
  for (std::size_t i = 0; i < bytes.size(); i++) {
    if (core.mem_r8(at + static_cast<std::uint32_t>(i)) != bytes[i]) {
      return false;
    }
  }
  return true;
}

void writeBytes(Core &core, std::uint32_t at, std::span<const std::uint8_t> bytes) {
  for (std::size_t i = 0; i < bytes.size(); i++) {
    core.mem_w8(at + static_cast<std::uint32_t>(i), bytes[i]);
  }
}

// "منجز" (complete) at 0x80013D94, four letters in an eight-byte slot, becomes "مكتمل" in the patch's encoding.
void finishedWord(Core &core) {
  constexpr std::uint32_t kComplete = 0x80013D94u;
  constexpr std::array<std::uint8_t, 5> kOld{0xC7, 0xCC, 0x63, 0x73, 0x00};
  constexpr std::array<std::uint8_t, 6> kNew{0xC7, 0xC0, 0x5B, 0xC8, 0xC2, 0x00};
  if (bytesAre(core, kComplete, kOld)) {
    writeBytes(core, kComplete, kNew);
  }
}

// The event names come in pairs, the event list's broken over two lines then the sign's on one; the list's box holds
// one line, so its copy takes the sign's one-line text (the line break becomes a space, or goes when it leads).
void oneLineEvents(Core &core) {
  constexpr std::uint32_t kFirst = 0x80012800u;
  constexpr std::uint32_t kEnd = 0x80013C74u;
  std::uint32_t at = kFirst;
  while (at < kEnd) {
    std::uint32_t end = at;
    bool broken = false;
    while (end < kEnd && core.mem_r8(end) != 0u) {
      broken = broken || core.mem_r8(end) == 0x0Au;
      end++;
    }
    std::uint32_t next = end;
    while (next < kEnd && core.mem_r8(next) == 0u) {
      next++;
    }
    if (broken && next < kEnd) {
      // The pair's one-line twin: the same bytes with the break as a space, or without a leading break.
      const bool leading = core.mem_r8(at) == 0x0Au;
      const std::uint32_t from = leading ? at + 1u : at;
      bool twin = true;
      std::uint32_t t = next;
      for (std::uint32_t i = from; i < end; i++, t++) {
        const std::uint8_t c = core.mem_r8(i) == 0x0Au ? 0x20u : core.mem_r8(i);
        twin = twin && core.mem_r8(t) == c;
      }
      twin = twin && core.mem_r8(t) == 0u;
      if (twin) {
        for (std::uint32_t i = from; i < end; i++) {
          core.mem_w8(i - (from - at), core.mem_r8(i) == 0x0Au ? 0x20u : core.mem_r8(i));
        }
        if (leading) {
          core.mem_w8(end - 1u, 0u);
        }
      }
    }
    at = next;
  }
}

// The patched glyph emitter draws the small (8x8) text with its 16-high Arabic glyphs bottom-aligned on the 8-high
// line, eight up (0x80078D24: y += height - 16), so small text sits four higher than ordinary text beside it (the item
// list's second column). Through four free words before 0x80039F4C it moves half that, centring the glyphs on the line.
void centreSmallText(Core &core) {
  constexpr std::array<std::uint8_t, 8> kOld{0x21, 0x90, 0x49, 0x02, 0x10, 0x00, 0x1E, 0x24}; // addu s2,s2,t1; li fp,16
  constexpr std::array<std::uint8_t, 16> kFree{};
  if (!bytesAre(core, 0x80078D28u, kOld) || !bytesAre(core, 0x80039F3Cu, kFree)) {
    return;
  }
  constexpr std::array<std::uint8_t, 8> kJump{0xCF, 0xE7, 0x00, 0x08, 0x43, 0x48, 0x09, 0x00}; // j cave; sra t1,t1,1
  constexpr std::array<std::uint8_t, 12> kCave{
      0x21, 0x90, 0x49, 0x02, 0x4C, 0xE3, 0x01, 0x08, 0x10, 0x00, 0x1E, 0x24}; // addu s2,s2,t1; j 0x80078D30; li fp,16
  writeBytes(core, 0x80039F3Cu, kCave);
  writeBytes(core, 0x80078D28u, kJump);
}

// The item table (0x800A2BE8, 12 bytes an item) flags at +3 the names retail breaks over two lines, and the item list
// draws those four higher (0x8003777C); the translation's names are on one line, so a name with no line break loses the
// flag and sits level with its neighbour.
void levelItemNames(Core &core) {
  constexpr std::uint32_t kItems = 0x800A2BE8u;
  constexpr std::uint32_t kCount = 168; // the items; the entries after them (events, labels) use +3 otherwise
  for (std::uint32_t item = 0; item < kCount; item++) {
    const std::uint32_t entry = kItems + item * 12u;
    const std::uint32_t name = core.mem_r32(entry + 4u);
    if (core.mem_r8(entry + 3u) == 0u || name < 0x80010000u || name >= 0x80020000u) {
      continue;
    }
    bool broken = false;
    for (std::uint32_t at = name; at < name + 64u && core.mem_r8(at) != 0u; at++) {
      broken = broken || core.mem_r8(at) == 0x0Au;
    }
    if (!broken) {
      core.mem_w8(entry + 3u, 0u);
    }
  }
}

// The status page's "AP" (0x8001068C) lies before MAIN's string area, so the patched emitter draws it through retail's
// Latin cells, which now hold Arabic letters. Its call (0x800392D0) takes "نقاط المغامرة" (adventure points, the
// translation's own words for AP) from free words after the patch's code, 0x05 first to mark it Arabic.
void adventurePointsLabel(Core &core) {
  constexpr std::uint32_t kLoad = 0x800392D0u;
  constexpr std::uint32_t kLabel = 0x80014900u;
  constexpr std::array<std::uint8_t, 4> kOld{0x8C, 0x06, 0xE7, 0x24}; // addiu a3, a3, 0x068C
  constexpr std::array<std::uint8_t, 16> kFree{};
  constexpr std::array<std::uint8_t, 15> kText{
      0x05, 0xCB, 0xBC, 0x51, 0xA5, 0x20, 0x50, 0xC3, 0xC8, 0xB4, 0x51, 0xC7, 0x71, 0x56, 0x00};
  if (!bytesAre(core, kLoad, kOld) || !bytesAre(core, kLabel, kFree)) {
    return;
  }
  writeBytes(core, kLabel, kText);
  constexpr std::array<std::uint8_t, 4> kNew{0x00, 0x49, 0xE7, 0x24}; // addiu a3, a3, 0x4900
  writeBytes(core, kLoad, kNew);
}

// The events page draws each name from the left of its column (x 0x28 and 0xB8, calls 0x80038DC0 and 0x80038EDC), so
// Arabic names start mid-box; and the place banner (call 0x80073868) centres its name by counting bytes as 8-pixel
// letters, so the narrower Arabic name sits at the banner's left. All three calls go through a cave in free words
// (0x80014940) that measures the text's widest line with the patch's own width routine (0x8007932C). An event name
// (entry 0x80014940) ends 100 pixels past its column's x, at the right of the column's box; the place name (entry
// 0x8001494C) is centred on the screen's middle (x 0xA0), the banner's centre. Each is then drawn as before.
void alignListAndBanner(Core &core) {
  constexpr std::uint32_t kCave = 0x80014940u;
  constexpr std::uint32_t kEventsEntry = kCave;
  constexpr std::uint32_t kBannerEntry = kCave + 0xCu;
  constexpr std::array<std::uint32_t, 2> kEventCalls{0x80038DC0u, 0x80038EDCu};
  constexpr std::uint32_t kBannerCall = 0x80073868u;
  constexpr std::uint32_t kDrawSmall = 0x0C01E4C9u; // jal 0x80079324
  constexpr std::uint32_t kDraw = 0x0C01E4DDu;      // jal 0x80079374
  constexpr std::array<std::uint32_t, 43> kCode{
      0x27BDFFD0u, 0x10000004u, 0xAFA00028u, 0x27BDFFD0u, 0x24080001u, 0xAFA80028u, 0xAFBF002Cu, 0xAFA40020u,
      0xAFA50014u, 0xAFA60018u, 0xAFA7001Cu, 0xAFA00024u, 0x00E02025u, 0x0C01E4CBu, 0x00002825u, 0x8FA80024u,
      0x00000000u, 0x0102482Bu, 0x11200002u, 0x00000000u, 0xAFA20024u, 0x9088FFFFu, 0x2409000Au, 0x1109FFF5u,
      0x00000000u, 0x8FAA0024u, 0x8FA40020u, 0x8FA80028u, 0x8FA50014u, 0x8FA60018u, 0x8FA7001Cu, 0x8FBF002Cu,
      0x15000005u, 0x00000000u, 0x24840064u, 0x008A2023u, 0x0801E4C9u, 0x27BD0030u, 0x000A5042u, 0x240400A0u,
      0x008A2023u, 0x0801E4DDu, 0x27BD0030u};
  for (const std::uint32_t call : kEventCalls) {
    if (core.mem_r32(call) != kDrawSmall) {
      return;
    }
  }
  if (core.mem_r32(kBannerCall) != kDraw) {
    return;
  }
  for (std::uint32_t i = 0; i < kCode.size(); i++) {
    if (core.mem_r32(kCave + (i * 4u)) != 0u) {
      return;
    }
  }
  for (std::uint32_t i = 0; i < kCode.size(); i++) {
    core.mem_w32(kCave + (i * 4u), kCode[i]);
  }
  const auto jalTo = [](std::uint32_t target) {
    return 0x0C000000u | ((target & 0x0FFFFFFFu) >> 2);
  };
  for (const std::uint32_t call : kEventCalls) {
    core.mem_w32(call, jalTo(kEventsEntry));
  }
  core.mem_w32(kBannerCall, jalTo(kBannerEntry));
}

} // namespace

void adjustText(Core &core) {
  finishedWord(core);
  oneLineEvents(core);
  centreSmallText(core);
  levelItemNames(core);
  adventurePointsLabel(core);
  alignListAndBanner(core);
}

} // namespace tomba::arabic_patch

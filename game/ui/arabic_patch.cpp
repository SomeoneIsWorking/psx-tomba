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
  constexpr std::uint32_t kFirst = 0x80013A00u;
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

} // namespace

void adjustText(Core &core) {
  finishedWord(core);
  oneLineEvents(core);
  centreSmallText(core);
}

} // namespace tomba::arabic_patch

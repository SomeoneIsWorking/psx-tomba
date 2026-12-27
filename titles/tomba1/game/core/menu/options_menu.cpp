#include "options_menu.h"

#include "core.h"
#include "game.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "guest_task_slots.h"
#include "resumable_guest_call.h"
#include "tomba1/game/render/packet_pool.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace tomba1 {
namespace {

using psx::cpu::kRa;
using psx::cpu::kSp;

constexpr std::uint32_t kPressed = 0x1F8001FCu; // this frame's new presses
constexpr std::uint16_t kUp = 0x10u;
constexpr std::uint16_t kDown = 0x40u;
constexpr std::uint16_t kConfirm = 0x4008u; // Cross or Start
constexpr std::uint32_t kPlaySfx = 0x8001FFE8u;
constexpr std::uint32_t kPlaySfxNote = 0x80020058u; // (10, 10): the confirm sound
constexpr std::uint32_t kMoveSfx = 8u;
constexpr std::uint32_t kConfirmSfx = 10u;

// The title task's record: its state, sub-state, the menu's input step, the idle timer and the selection.
constexpr std::uint32_t kCurrentTask = 0x1F8001D4u;
constexpr std::uint32_t kTitleTask = 0x80019844u;
constexpr std::uint32_t kState = 0x48u;
constexpr std::uint32_t kSubState = 0x4Au;
constexpr std::uint32_t kStep = 0x4Cu;
constexpr std::uint32_t kIdle = 0x58u;
constexpr std::uint32_t kSelection = 0x69u;
constexpr std::uint16_t kTitleScreen = 4;
constexpr std::uint16_t kMenu = 3;
constexpr std::uint16_t kIdleFields = 0x3CCu;
constexpr std::uint8_t kOptions = 2;

// The pause menu (updatePauseMenu, drawPauseMenu): open, the page (0 Select's list, 1 Start's menu, 2 and 3 its Exit
// and Load questions) and the selected row.
constexpr std::uint32_t kPauseStep = 0x8001D6C0u;
constexpr std::uint32_t kPauseDraw = 0x8004F5A4u;
constexpr std::uint32_t kPauseOpen = 0x1F8001C6u;
constexpr std::uint32_t kPage = 0x1F8003CDu;
constexpr std::uint32_t kRow = 0x8009C10Bu;
constexpr std::uint8_t kStartMenu = 1;

// Start's menu: Pause, Options, Exit Game, Load Game. Retail has no Options, so its rows are 0, 1 and 2.
constexpr std::uint8_t kOptionsRow = 1;
constexpr std::uint8_t kLastRow = 3;

constexpr std::uint8_t retailRow(std::uint8_t row) {
  return row > kOptionsRow ? row - 1u : row;
}
constexpr std::uint8_t shownRow(std::uint8_t row) {
  return row >= kOptionsRow ? row + 1u : row;
}

// The menu's words: {s16 x, y; glyph string ending in 0xFF}, x -1 at the end. The table before Exit's question has
// room for the three rows only, so the longer one covers that question's first entry while the menu draws.
constexpr std::uint32_t kWords = 0x8007ED10u;
constexpr std::uint32_t kWordBytes = 8u;
constexpr std::uint32_t kRetailRows = 3u;
constexpr std::int16_t kTop = 72;
constexpr std::int16_t kPitch = 16;
// "ptions" in the pause font (retail's letters only: it has no capital O, which is the small one drawn taller).
constexpr std::array<std::uint8_t, 8> kOptionsWord{0x00, 0x12, 0x14, 0x0E, 0x11, 0x10, 0x13, 0xFF};
constexpr std::int16_t kOptionsX = 128;
constexpr std::uint32_t kScratchBytes = 0x20u;

// The small o in the font's cell, and the O drawn from it.
constexpr std::uint8_t kSmallO = 0x11;
constexpr std::uint32_t kGlyphPlaces = 0x8007EC94u; // -> {u, v} by glyph
constexpr std::uint8_t kSmallTop = 5;
constexpr std::uint8_t kSmallBottom = 15;
constexpr std::int16_t kCapitalTop = 3;
constexpr std::int16_t kGlyphWidth = 8;
constexpr std::uint16_t kFontPage = 0x14u;      // 4-bit, page (256, 256)
constexpr std::uint16_t kFontPalette = 0x78D6u; // (0x160, 0x1E3)
constexpr std::uint32_t kQuadBytes = 0x28u;
constexpr std::uint32_t kRawTexturedQuad = 0x2D000000u;
constexpr std::uint32_t kOrderingTable = 0x1F8001E0u;
constexpr std::uint32_t kPauseSlot = 4u;

// The menu's frame: a sprite of textured pieces {.., u8 w, h at +0xA, .., s8 dx, dy at +0xE}.
constexpr std::uint32_t kSprites = 0x1F8002D8u;
constexpr std::uint32_t kFrameSprite = 0x80012A98u; // -> its number
constexpr std::uint32_t kPieceBytes = 0x10u;

void sound(Core &core, std::uint32_t function, std::uint32_t id) {
  psx::cpu::callGuestNow(core, "OptionsMenu::sound", function, id, id);
}

// Puts bytes of the guest back when it goes.
class Restored {
public:
  Restored(Core &core, std::uint32_t address, std::size_t bytes) : core_(core), address_(address), held_(bytes) {
    for (std::size_t i = 0; i < bytes; ++i) {
      held_[i] = core.mem_r8(address + static_cast<std::uint32_t>(i));
    }
  }
  Restored(const Restored &) = delete;
  Restored &operator=(const Restored &) = delete;
  Restored(Restored &&) = delete;
  Restored &operator=(Restored &&) = delete;
  ~Restored() {
    for (std::size_t i = 0; i < held_.size(); ++i) {
      core_.mem_w8(address_ + static_cast<std::uint32_t>(i), held_[i]);
    }
  }

private:
  Core &core_;
  std::uint32_t address_;
  std::vector<std::uint8_t> held_;
};

struct Pieces {
  std::uint32_t at;
  std::uint32_t count;
};

Pieces framePieces(Core &core) {
  const std::uint32_t sprites = core.mem_r32(kSprites);
  const std::uint32_t entry = sprites + (core.mem_r16(kFrameSprite) * 4u);
  return {.at = sprites + static_cast<std::uint32_t>(static_cast<std::int32_t>(core.mem_r16s(entry + 2u))),
          .count = core.mem_r16(entry)};
}

// One row taller: what lies under the middle moves down, the row of pieces that reaches it stretches.
void growFrame(Core &core, const Pieces &pieces) {
  int top = INT16_MAX;
  int bottom = INT16_MIN;
  const auto dy = [&core](std::uint32_t piece) {
    return static_cast<int>(static_cast<std::int8_t>(core.mem_r8(piece + 0xFu)));
  };
  for (std::uint32_t i = 0; i < pieces.count; ++i) {
    const std::uint32_t piece = pieces.at + (i * kPieceBytes);
    top = std::min(top, dy(piece));
    bottom = std::max(bottom, dy(piece) + core.mem_r8(piece + 0xBu));
  }
  const int middle = (top + bottom) / 2;
  for (std::uint32_t i = 0; i < pieces.count; ++i) {
    const std::uint32_t piece = pieces.at + (i * kPieceBytes);
    if (dy(piece) >= middle) {
      core.mem_w8(piece + 0xFu, static_cast<std::uint8_t>(dy(piece) + kPitch));
    } else if (dy(piece) + core.mem_r8(piece + 0xBu) >= middle) {
      core.mem_w8(piece + 0xBu, static_cast<std::uint8_t>(core.mem_r8(piece + 0xBu) + kPitch));
    }
  }
}

void capitalO(Core &core, std::int16_t x, std::int16_t y) {
  const std::uint32_t packet = PacketPool::reserve(core, kQuadBytes);
  core.mem_w32(PacketPool::kCursor, core.mem_r32(PacketPool::kCursor) + kQuadBytes);
  const std::uint8_t u = core.mem_r8(kGlyphPlaces + (kSmallO * 2u));
  const std::uint8_t v = core.mem_r8(kGlyphPlaces + (kSmallO * 2u) + 1u);
  core.mem_w32(packet + 4u, kRawTexturedQuad | 0x00808080u);
  const std::array<std::uint16_t, 4> words{kFontPalette, kFontPage, 0u, 0u};
  for (std::uint32_t corner = 0; corner < words.size(); ++corner) {
    const std::uint32_t at = packet + 8u + (corner * 8u);
    const bool right = (corner & 1u) != 0u;
    const bool low = corner >= 2u;
    core.mem_w16(at, static_cast<std::uint16_t>(x + (right ? kGlyphWidth : 0)));
    core.mem_w16(at + 2u, static_cast<std::uint16_t>(y + (low ? kSmallBottom : kCapitalTop)));
    core.mem_w8(at + 4u, static_cast<std::uint8_t>(u + (right ? kGlyphWidth : 0)));
    core.mem_w8(at + 5u, static_cast<std::uint8_t>(v + (low ? kSmallBottom : kSmallTop)));
    core.mem_w16(at + 6u, words.at(corner));
  }
  const std::uint32_t slot = core.mem_r32(kOrderingTable) + kPauseSlot;
  core.mem_w32(packet, 0x09000000u | (core.mem_r32(slot) & 0x00FFFFFFu));
  core.mem_w32(slot, (core.mem_r32(slot) & 0xFF000000u) | (packet & 0x00FFFFFFu));
}

} // namespace

bool OptionsMenu::installResident(const InstallOverride &install) {
  return install(kPauseStep, "OptionsMenu::pauseStep", pauseStep) &&
         install(kPauseDraw, "OptionsMenu::pauseDraw", pauseDraw);
}

void OptionsMenu::open(Core &core) {
  sound(core, kPlaySfxNote, kConfirmSfx);
  core.game->rml_overlay.setVisible(true);
  lucent::info("options-menu", "the port's menu opens");
}

bool OptionsMenu::onTitle(Core &core) {
  const std::uint32_t record = core.mem_r32(kCurrentTask);
  return record != 0u && core.mem_r32(record + kTaskRecordEntry) == kTitleTask &&
         core.mem_r16(record + kState) == kTitleScreen && core.mem_r16(record + kSubState) == kMenu;
}

bool OptionsMenu::pauseOpen(Core &core) {
  return core.mem_r16(kPauseOpen) == 1u;
}

void OptionsMenu::titleInput(Core &core) {
  if (!onTitle(core)) {
    return;
  }
  const std::uint32_t record = core.mem_r32(kCurrentTask);
  if (core.game->rml_overlay.visible()) {
    core.mem_w16(record + kIdle, kIdleFields);
    return;
  }
  const std::uint16_t pressed = core.mem_r16(kPressed);
  if (core.mem_r16(record + kStep) != 0u || (pressed & kConfirm) == 0u ||
      core.mem_r8(record + kSelection) != kOptions) {
    return;
  }
  core.mem_w16(kPressed, static_cast<std::uint16_t>(pressed & ~kConfirm));
  open(core);
}

void OptionsMenu::pauseStep(Core *host) {
  Core &core = *host;
  const std::uint32_t caller = core.r[kRa];
  const bool wasOpen = pauseOpen(core);
  const std::uint8_t page = core.mem_r8(kPage);
  const std::uint8_t row = core.mem_r8(kRow);
  const bool menu = wasOpen && page == kStartMenu;
  if (menu) {
    const std::uint16_t pressed = core.mem_r16(kPressed);
    if ((pressed & kConfirm) != 0u && row == kOptionsRow) {
      open(core);
      return;
    }
    if ((pressed & kConfirm) == 0u && (pressed & (kUp | kDown)) != 0u) {
      const bool up = (pressed & kUp) != 0u && row > 0u;
      const bool down = !up && (pressed & kDown) != 0u && row < kLastRow;
      if (up || down) {
        core.mem_w8(kRow, up ? row - 1u : row + 1u);
        sound(core, kPlaySfx, kMoveSfx);
      }
      return;
    }
    core.mem_w8(kRow, retailRow(row));
  }
  psx::cpu::callOriginalResumingToReturn(core, "OptionsMenu::pauseStep", kPauseStep, caller);
  // Back from a question the guest selects the row it belongs to, by its own number.
  if (wasOpen && pauseOpen(core) && core.mem_r8(kPage) == kStartMenu) {
    core.mem_w8(kRow, menu ? row : shownRow(core.mem_r8(kRow)));
  }
}

void OptionsMenu::pauseDraw(Core *host) {
  Core &core = *host;
  const std::uint32_t caller = core.r[kRa];
  if (core.game->rml_overlay.visible()) {
    return; // the port's menu stands in its place
  }
  if (core.mem_r8(kPage) != kStartMenu) {
    psx::cpu::callOriginalResumingToReturn(core, "OptionsMenu::pauseDraw", kPauseDraw, caller);
    return;
  }
  const Pieces pieces = framePieces(core);
  const Restored words(core, kWords, ((kRetailRows + 2u) * kWordBytes));
  const Restored frame(core, pieces.at, static_cast<std::size_t>(pieces.count) * kPieceBytes);
  const std::uint32_t scratch = core.r[kSp] - kScratchBytes;
  const psx::cpu::GuestFrameScope stack(core, scratch);
  for (std::uint32_t i = 0; i < kOptionsWord.size(); ++i) {
    core.mem_w8(scratch + 0x10u + i, kOptionsWord.at(i));
  }
  for (std::uint32_t row = kRetailRows; row > kOptionsRow; --row) {
    const std::uint32_t from = kWords + ((row - 1u) * kWordBytes);
    const std::uint32_t to = kWords + (row * kWordBytes);
    core.mem_w16(to, core.mem_r16(from));
    core.mem_w16(to + 2u, static_cast<std::uint16_t>(core.mem_r16(from + 2u) + kPitch));
    core.mem_w32(to + 4u, core.mem_r32(from + 4u));
  }
  core.mem_w16(kWords + kWordBytes, static_cast<std::uint16_t>(kOptionsX));
  core.mem_w16(kWords + kWordBytes + 2u, static_cast<std::uint16_t>(kTop + kPitch));
  core.mem_w32(kWords + kWordBytes + 4u, scratch + 0x10u);
  core.mem_w16(kWords + ((kRetailRows + 1u) * kWordBytes), 0xFFFFu);
  growFrame(core, pieces);
  capitalO(core, kOptionsX, kTop + kPitch); // linked first, so drawn over the frame
  psx::cpu::callOriginalResumingToReturn(core, "OptionsMenu::pauseDraw", kPauseDraw, caller);
}

} // namespace tomba1

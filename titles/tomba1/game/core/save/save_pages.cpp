#include "save_pages.h"

#include "core.h"
#include "game.h"
#include "overlay_images.h"
#include "r3000.h"
#include "resumable_guest_call.h"
#include "save_file.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tomba1 {
namespace {

using psx::cpu::kA0;
using psx::cpu::kRa;
using psx::cpu::kV0;

constexpr std::uint32_t kScreenStep = 0x800E8EB8u;  // memCardScreenStep: -1 leaves the page, 1 a save loaded
constexpr std::uint32_t kDrawMessage = 0x800EAD70u; // memCardDrawMessage(n)
constexpr std::uint32_t kDrawSlots = 0x800EA448u;   // memCardDrawSlotSelect

// MENU_STATE.
constexpr std::uint32_t kPage = 0x800A3941u;
constexpr std::uint32_t kStep = 0x800A3942u; // of the file list, or of the format page
constexpr std::uint32_t kTimer = 0x800A3944u;
constexpr std::uint32_t kCard = 0x800A3958u;
constexpr std::uint32_t kMessage = 0x800A395Au;
constexpr std::uint32_t kSaving = 0x800A395Cu; // else loading
constexpr std::uint8_t kPageSlot = 1;
constexpr std::uint8_t kPageCard = 2;
// The file list's steps that wait for an answer, and the format page's.
constexpr std::uint8_t kListing = 1; // reads the directory into the list, then goes to the next
constexpr std::uint8_t kListed = 2;
constexpr std::uint8_t kLoadQuestion = 13;
constexpr std::uint8_t kNewSaveQuestion = 15;
constexpr std::uint8_t kFormatQuestion = 1;
constexpr std::uint8_t kFormatDone = 4;
constexpr std::uint16_t kReading = 1;

constexpr std::uint32_t kCards = 0x800F5DD0u;
constexpr std::uint32_t kCardSize = 0x15Au;
constexpr std::uint32_t kCardStatus = 0x140u;  // 0 readable, 1 not formatted
constexpr std::uint32_t kFileNumbers = 0x148u; // s8 per block
constexpr std::uint16_t kReadable = 0;
constexpr std::uint16_t kNotFormatted = 1;
constexpr std::uint32_t kSelectedSlot = 0x800F5DC4u; // 1, 2, or 0 with no card
constexpr std::uint32_t kProbed = 0x800F5DC8u;
constexpr std::uint32_t kAnswerNo = 0x800F5DB8u; // the yes/no cursor: 0 yes

// The list, per card: the shown rows' block indexes and their count, and each block's summary, whose first field is -1
// for a block with no save.
constexpr std::uint32_t kRows = 0x800F5D6Cu;
constexpr std::uint32_t kRowsSize = 0x20u;
constexpr std::uint32_t kRowCount = 0x800F5DACu;
constexpr std::uint32_t kSummaries = 0x800F608Au;
constexpr std::uint32_t kSummarySize = 0x14u;
constexpr std::uint32_t kSummariesSize = 15u * kSummarySize;
constexpr std::uint16_t kNoSave = 0xFFFFu;
constexpr std::uint32_t kCursor = 0x800A3956u;
constexpr std::array<std::uint32_t, 3> kCursorPlaces{0x800F5D60u, 0x800F5D64u, 0x800F5D68u}; // target, y, scroll

constexpr std::uint32_t kPressed = 0x1F8001FCu;
constexpr std::uint32_t kCross = 0x4000u;
constexpr std::uint32_t kCircle = 0x2000u;
constexpr std::uint32_t kLeave = 0xFFFFFFFFu;

// The title's load runs as the game task's state 2, gameLoadSaveState.
constexpr std::uint32_t kCurrentTask = 0x1F8001D4u;
constexpr std::uint32_t kTaskState = 0x48u;
constexpr std::uint16_t kTitleLoad = 2;

// Messages by number: a zero-length wording is not drawn at all.
constexpr std::uint32_t kStrings = 0x800F5630u;
struct Wording {
  std::uint8_t message;
  std::string_view text; // no longer than retail's, which it overwrites
};
constexpr std::array kWords{
    Wording{.message = 1, .text = ""},                          // Now checking...
    Wording{.message = 2, .text = "Saves are not\navailable."}, // There is no Memory Card present.
    Wording{.message = 3, .text = ""},                          // New Memory Card inserted.
    Wording{.message = 4, .text = "There is no room for\nanother save."},
    Wording{.message = 6, .text = "Saves are not\navailable."},         // Failed to format the Memory Card.
    Wording{.message = 9, .text = ""},                                  // Formatting the Memory Card.
    Wording{.message = 10, .text = ""},                                 // Now formatted.
    Wording{.message = 11, .text = "Choose a save."},                   // Choose a block.
    Wording{.message = 12, .text = ""},                                 // Do you want to format the Memory Card?
    Wording{.message = 13, .text = "Choose a save.\n(Overwriting)"},    // Choose a block. (Overwriting)
    Wording{.message = 14, .text = "No saved games."},                  // No block found for Tomba!
    Wording{.message = 16, .text = "Load this save?\n \n    Yes   No"}, // Is this block okay?
    Wording{.message = 17, .text = ""},                                 // Choose a Memory Card slot.
};
// The free block's row, which the list draws from the same strings.
constexpr Wording kNewSave{.message = 15, .text = "New save."}; // New block.
constexpr std::int16_t kNewLine = -3;
constexpr std::int16_t kEnd = -1;

std::int16_t glyph(char letter) {
  constexpr int kLetters = 74;  // code - ASCII from 'E' on, and for marks
  constexpr int kCapitals = 35; // for 'A' to 'D'
  if (letter == '\n') {
    return kNewLine;
  }
  return static_cast<std::int16_t>(letter + (letter >= 'A' && letter <= 'D' ? kCapitals : kLetters));
}

void write(Core &c, const Wording &word) {
  std::uint32_t at = c.mem_r32(kStrings + (word.message * 4u));
  for (const char letter : word.text) {
    c.mem_w16(at, static_cast<std::uint16_t>(glyph(letter)));
    at += 2u;
  }
  c.mem_w16(at, static_cast<std::uint16_t>(kEnd));
}

// Answers the question on screen through the page's own confirm.
void answerYes(Core &c) {
  c.mem_w32(kAnswerNo, 0);
  c.mem_w16(kPressed, static_cast<std::uint16_t>(c.mem_r16(kPressed) | kCross));
}

// The saves newest first; to save, one free block leads them and the autosave, which is not the player's to write, is
// left out.
void orderList(Core &c) {
  struct Row {
    std::uint16_t block = 0;
    std::uint64_t writtenAt = 0; // 0 for a save older than the stamps
  };
  const std::uint32_t card = c.mem_r16(kCard);
  const std::uint32_t rows = kRows + (card * kRowsSize);
  const std::uint32_t count = kRowCount + (card * 2u);
  const bool saving = c.mem_r16(kSaving) != 0;
  std::vector<Row> saves;
  std::optional<Row> free;
  for (std::uint32_t index = 0; index < c.mem_r16(count); ++index) {
    Row row{.block = c.mem_r16(rows + (index * 2u))};
    if (c.mem_r16(kSummaries + (card * kSummariesSize) + (row.block * kSummarySize)) == kNoSave) {
      free = free.value_or(row);
      continue;
    }
    const std::string name = SaveFile::name(c.mem_r8(kCards + (card * kCardSize) + kFileNumbers + row.block));
    if (saving && c.game->cardAutosave.owns(name.c_str())) {
      continue;
    }
    const int file = c.game->memcard.dirFind(name.c_str());
    row.writtenAt = file > 0 ? c.game->memcard.writtenAt(file).value_or(0) : 0;
    saves.push_back(row);
  }
  std::ranges::stable_sort(saves, std::ranges::greater{}, &Row::writtenAt);
  if (free) {
    write(c, kNewSave);
    saves.insert(saves.begin(), *free);
  }
  if (saves.empty()) {
    return; // the page has no empty list: retail's stands
  }
  for (std::uint32_t index = 0; index < saves.size(); ++index) {
    c.mem_w16(rows + (index * 2u), saves[index].block);
  }
  c.mem_w16(count, static_cast<std::uint16_t>(saves.size()));
  c.mem_w16(kCursor, 0);
  for (const std::uint32_t place : kCursorPlaces) {
    c.mem_w16(place, 0);
  }
}

void screenStep(Core *core) {
  Core &c = *core;
  const std::uint32_t returnTo = c.r[kRa];
  const std::uint16_t pressed = c.mem_r16(kPressed);
  const std::uint8_t page = c.mem_r8(kPage);
  const std::uint8_t step = c.mem_r8(kStep);
  if (page == kPageSlot && c.mem_r32(kProbed) != 0 && c.mem_r32(kSelectedSlot) != 0 && (pressed & kCircle) == 0) {
    c.mem_w16(kCard, static_cast<std::uint16_t>(c.mem_r32(kSelectedSlot) - 1u));
    c.mem_w16(kMessage, kReading);
    c.mem_w16(kTimer, 1);
    c.mem_w8(kStep, 0);
    c.mem_w8(kPage, kPageCard);
    c.r[kV0] = 0;
    return;
  }
  if (page == kPageCard) {
    const std::uint16_t status = c.mem_r16(kCards + (c.mem_r16(kCard) * kCardSize) + kCardStatus);
    const bool titleLoad = c.mem_r16(c.mem_r32(kCurrentTask) + kTaskState) == kTitleLoad;
    if ((status == kReadable && (step == kNewSaveQuestion || (step == kLoadQuestion && titleLoad))) ||
        (status == kNotFormatted && c.mem_r16(kSaving) != 0 && (step == kFormatQuestion || step == kFormatDone))) {
      answerYes(c);
    }
  }
  psx::cpu::callOriginalResumingToReturn(c, "SavePages::screenStep", kScreenStep, returnTo);
  c.mem_w16(kPressed, pressed);
  if (page == kPageCard && step == kListing && c.mem_r8(kStep) == kListed &&
      c.mem_r16(kCards + (c.mem_r16(kCard) * kCardSize) + kCardStatus) == kReadable) {
    orderList(c);
  }
  // Back from the list went to the slot page, which is no longer there.
  if (page == kPageCard && c.mem_r8(kPage) == kPageSlot && (pressed & (kCircle | kCross)) != 0) {
    c.r[kV0] = kLeave;
  }
}

void drawMessage(Core *core) {
  Core &c = *core;
  const auto *word = std::ranges::find(kWords, c.r[kA0], &Wording::message);
  if (word != kWords.end()) {
    if (word->text.empty()) {
      return;
    }
    write(c, *word);
  }
  psx::cpu::callOriginalResumingToReturn(c, "SavePages::drawMessage", kDrawMessage, c.r[kRa]);
}

void drawSlots(Core *) {}

} // namespace

bool SavePages::installOverlay(const InstallOverride &install, std::uint64_t contentIdentity) {
  return contentIdentity != kCardPagesOverlay || (install(kScreenStep, "SavePages::screenStep", screenStep) &&
                                                  install(kDrawMessage, "SavePages::drawMessage", drawMessage) &&
                                                  install(kDrawSlots, "SavePages::drawSlots", drawSlots));
}

} // namespace tomba1

#include "scene/card_pages.h"

#include "card_browser.h"
#include "card_load_machine.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "game.h"
#include "guest_call.h"
#include "native_dispatch.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tomba::scene {
namespace {

using namespace card;

constexpr std::uint32_t kSlotPage = 0x8018DD38u;
constexpr std::uint32_t kFormatPage = 0x8018E2B4u;
constexpr std::uint32_t kBuildList = 0x8018D74Cu;
constexpr std::uint32_t kSaveList = 0x8018E6BCu;
constexpr std::uint32_t kSaveConfirm = 0x8018E95Cu;
constexpr std::uint32_t kLoadList = 0x8018ED94u;
constexpr std::uint32_t kLoadConfirm = 0x8018EFDCu;
constexpr std::uint32_t kMessage = 0x8018F414u;
constexpr std::uint32_t kDraw = 0x8018F854u;

// The browser's pages and card operations.
constexpr std::uint32_t kState = 0x00u;
constexpr std::uint32_t kStep = 0x01u;
constexpr std::uint32_t kSubStep = 0x02u;
constexpr std::uint8_t kStateRead = 2;
constexpr std::uint8_t kStateFormat = 5;
constexpr std::uint8_t kStateSaveList = 6;
constexpr std::uint8_t kStateSave = 8;
constexpr std::uint8_t kStateLoadList = 10;
constexpr std::uint8_t kStateLoad = 12;
constexpr std::uint8_t kStateLoaded = 13;
constexpr std::uint8_t kStateMessage = 14;
constexpr std::uint8_t kOpInfo = 0x10;
constexpr std::uint8_t kOpFormat = 0x0A;
constexpr std::uint8_t kOpWrite = 4;
constexpr std::uint8_t kOpRead = 1;
constexpr std::uint32_t kList = 0x08u;
constexpr std::uint32_t kEntrySize = 0x3Cu;
constexpr std::uint32_t kEntries = 4u;
constexpr std::uint32_t kIsSave = 2u; // 1 a save, 0 a free block
constexpr std::uint32_t kMode = 0x3Cu;
constexpr std::uint32_t kPortState = 0x4Au;  // + port
constexpr std::uint8_t kFirstNoCard = 3;     // below it the port has a card
constexpr std::uint32_t kPortCursor = 0x44u; // port + 1, and the port chosen last at +1
constexpr std::uint32_t kSavesRead = 0x4Eu;  // + port, the count of saves listed from the card
constexpr std::uint8_t kNotRead = 0xFFu;
constexpr std::uint32_t kCountdown = 0x50u;
constexpr std::uint32_t kPorts = 2;

// The page's two texts: the message and the line at the top, each a buffer pointer and the id it holds.
struct Text {
  std::uint32_t buffer, id;
};
constexpr Text kMessageText{.buffer = 0x0Cu, .id = 0x18u};
constexpr Text kTopText{.buffer = 0x10u, .id = 0x1Au};
constexpr std::uint32_t kTexts = 0x800A2854u; // pointers by id
constexpr std::uint32_t kStrcpy = 0x8009A5B0u;
constexpr std::uint16_t kNoText = 0xFFFFu;
constexpr std::uint16_t kCheckingText = 0x30;
constexpr std::uint16_t kFormatting = 0x4A;
constexpr std::uint16_t kSaving = 0x3B;
constexpr std::uint16_t kLoading = 0x47;
constexpr std::uint16_t kNoRoom = 0x37;
constexpr std::uint16_t kChooseWhere = 0x38;
constexpr std::uint16_t kChooseSave = 0x3F;

struct Wording {
  std::uint16_t id;
  std::string_view text;
};
constexpr Wording kWords[] = {
    {.id = kCheckingText, .text = ""},
    {.id = 0x31, .text = "Saves are\nnot available"},
    {.id = 0x32, .text = "No saved games"},
    {.id = 0x34, .text = ""},
    {.id = 0x35, .text = "This save\nis damaged"},
    {.id = 0x37, .text = "No room for\nanother save"},
    {.id = kChooseWhere, .text = "Choose where to save"},
    {.id = 0x3A, .text = "Replace this save?"},
    {.id = 0x3E, .text = "No saved games"},
    {.id = kChooseSave, .text = "Choose a save"},
    {.id = 0x40, .text = "Load this save?"},
    {.id = kFormatting, .text = ""},
    {.id = 0x4B, .text = "Saves are\nnot available"},
};

constexpr std::uint32_t kPadPressed = 0x800E7E68u;
constexpr std::uint16_t kConfirmOrBack = 0x6000u;
constexpr std::uint16_t kBack = 0x2000u;
constexpr std::uint32_t kPlaySound = 0x80074590u;
enum class Sound : std::uint8_t { Confirm = 0x11, Back = 0x14 };
constexpr std::uint16_t kAnswerBack = 2;
constexpr std::uint16_t kAnswerCancel = 3;

bool saving(Core &c, std::uint32_t browser) {
  return (c.mem_r8(browser + kMode) & 1u) != 0;
}

std::uint8_t portState(Core &c, std::uint32_t browser) {
  return c.mem_r8(browser + kPortState + c.mem_r8(browser + kPort));
}

void clear(Core &c, std::uint32_t browser, const Text &text) {
  if (c.mem_r16(browser + text.id) != kNoText) {
    c.mem_w8(c.mem_r32(browser + text.buffer), 0);
    c.mem_w16(browser + text.id, kNoText);
  }
}

void show(Core &c, std::uint32_t browser, std::uint16_t id) {
  psx::cpu::callGuestNow(c, __func__, kStrcpy, c.mem_r32(browser + kMessageText.buffer), c.mem_r32(kTexts + (id * 4u)));
  c.mem_w16(browser + kMessageText.id, id);
  clear(c, browser, kTopText);
}

void enter(Core &c, std::uint32_t browser, std::uint8_t state, std::uint8_t op) {
  c.mem_w8(browser + kState, state);
  c.mem_w8(browser + kSubStep, 0);
  c.mem_w8(browser + kStep, 0);
  c.mem_w8(browser + kOp, op);
}

// The answer the slot page gives for back: the pages before the browser.
void leave(Core &c, std::uint32_t browser, Sound sound) {
  psx::cpu::callGuestNow(c, __func__, kPlaySound, static_cast<std::uint32_t>(sound), 0u, 0u);
  c.mem_w16(c.mem_r32(kStatePtr) + kPageAnswer, saving(c, browser) ? kAnswerCancel : kAnswerBack);
}

// `page` for the browser in A0.
void original(Core &c, std::uint32_t page, const char *name) {
  psx::cpu::callOriginalToReturn(c, page, psx::cpu::ExecutionBudget::currentTurn(c), name);
}

void list(Core &c, std::uint32_t page, const char *name) {
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  if (portState(c, browser) == 0 && (c.mem_r16(kPadPressed) & kBack) != 0) {
    leave(c, browser, Sound::Back);
    return;
  }
  original(c, page, name);
}

// When the selected save was made, for the line under the list's question.
std::string selectedSaveMade(Core &c, std::uint32_t browser) {
  const std::uint32_t entry = c.mem_r32(browser + kList) + kEntries + (c.mem_r8(browser + kListIndex) * kEntrySize);
  if (c.mem_r8(entry + kIsSave) != 1u) {
    return "New save";
  }
  const auto name = fileName(c.mem_r8(entry));
  const int block = c.game->memcard.dirFind(name.data());
  const bool automatic = c.game->cardAutosave.owns(name.data());
  std::string made = automatic ? "Autosave" : "";
  const std::optional<std::uint64_t> writtenAt = block > 0 ? c.game->memcard.writtenAt(block) : std::nullopt;
  if (writtenAt) {
    const auto seconds = static_cast<std::time_t>(*writtenAt);
    std::array<char, 24> text{};
    if (const std::tm *when = std::localtime(&seconds)) {
      std::strftime(text.data(), text.size(), automatic ? " %d %b %H:%M" : "%d %b %Y %H:%M", when);
      made += text.data();
    }
  }
  return made;
}

void reword(Core &c, std::uint32_t browser, const Text &text) {
  const std::uint16_t id = c.mem_r16(browser + text.id);
  for (const Wording &word : kWords) {
    if (word.id != id) {
      continue;
    }
    std::string wording(word.text);
    if (id == kChooseWhere || id == kChooseSave) {
      wording += '\n' + selectedSaveMade(c, browser);
    }
    std::uint32_t at = c.mem_r32(browser + text.buffer);
    for (const char letter : wording) {
      c.mem_w8(at++, static_cast<std::uint8_t>(letter));
    }
    c.mem_w8(at, 0);
    return;
  }
}

} // namespace

void CardPages::slotPage(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  for (std::uint8_t port = 0; port < kPorts; ++port) {
    if (c.mem_r8(browser + kPortState + port) < kFirstNoCard) {
      c.mem_w8(browser + kPortCursor, port + 1u);
      c.mem_w8(browser + kPortCursor + 1u, port + 1u);
      c.mem_w8(browser + kPort, port);
      c.mem_w8(browser + kSavesRead + port, kNotRead); // an autosave writes the card without the browser
      show(c, browser, kCheckingText);
      enter(c, browser, kStateRead, kOpInfo);
      return;
    }
  }
  original(c, kSlotPage, "CardPages::slotPage");
}

void CardPages::formatPage(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  if (portState(c, browser) != 0) {
    original(c, kFormatPage, "CardPages::formatPage");
    return;
  }
  show(c, browser, kFormatting);
  enter(c, browser, kStateFormat, kOpFormat);
}

void CardPages::buildList(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  original(c, kBuildList, "CardPages::buildList");
  const std::uint8_t state = c.mem_r8(browser + kState);
  if (state != kStateSaveList && state != kStateLoadList) {
    return;
  }
  struct Entry {
    std::array<std::uint8_t, kEntrySize> bytes{};
    std::uint64_t writtenAt = 0; // 0 for a save older than the stamps
  };
  std::vector<Entry> saves;
  std::vector<Entry> free;
  Memcard &memcard = c.game->memcard;
  const std::uint32_t listed = c.mem_r32(browser + kList);
  const std::uint32_t count = c.mem_r16(listed);
  for (std::uint32_t index = 0; index < count; ++index) {
    Entry entry;
    for (std::uint32_t at = 0; at < kEntrySize; ++at) {
      entry.bytes[at] = c.mem_r8(listed + kEntries + (index * kEntrySize) + at);
    }
    if (entry.bytes[kIsSave] != 1u) {
      free.push_back(entry);
      continue;
    }
    const auto name = fileName(entry.bytes[0]);
    if (state == kStateSaveList && c.game->cardAutosave.owns(name.data())) {
      continue;
    }
    const int block = memcard.dirFind(name.data());
    entry.writtenAt = block > 0 ? memcard.writtenAt(block).value_or(0) : 0;
    saves.push_back(entry);
  }
  std::ranges::stable_sort(saves, std::ranges::greater{}, &Entry::writtenAt);
  if (!free.empty()) {
    saves.insert(saves.begin(), free.front());
  }
  c.mem_w16(listed, static_cast<std::uint16_t>(saves.size()));
  std::uint32_t at = listed + kEntries;
  for (const Entry &entry : saves) {
    for (const std::uint8_t byte : entry.bytes) {
      c.mem_w8(at++, byte);
    }
  }
  c.mem_w8(browser + kListIndex, 0);
  if (saves.empty()) {
    show(c, browser, kNoRoom);
    enter(c, browser, kStateMessage, c.mem_r8(browser + kOp));
  }
}

void CardPages::saveList(Core *core) {
  list(*core, kSaveList, "CardPages::saveList");
}

void CardPages::loadList(Core *core) {
  list(*core, kLoadList, "CardPages::loadList");
}

void CardPages::saveConfirm(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  const std::uint32_t entry = c.mem_r32(browser + kList) + kEntries + (c.mem_r8(browser + kListIndex) * kEntrySize);
  if (portState(c, browser) != 0 || c.mem_r8(entry + kIsSave) == 1u) {
    original(c, kSaveConfirm, "CardPages::saveConfirm");
    return;
  }
  show(c, browser, kSaving);
  enter(c, browser, kStateSave, kOpWrite);
}

void CardPages::loadConfirm(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  if (portState(c, browser) != 0 || (c.mem_r8(browser + kMode) & kFromTitle) == 0) {
    original(c, kLoadConfirm, "CardPages::loadConfirm");
    return;
  }
  show(c, browser, kLoading);
  enter(c, browser, kStateLoad, kOpRead);
}

void CardPages::message(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  if ((c.mem_r16(kPadPressed) & kConfirmOrBack) != 0) {
    leave(c, browser, Sound::Confirm);
    return;
  }
  original(c, kMessage, "CardPages::message");
}

void CardPages::draw(Core *core) {
  Core &c = *core;
  const std::uint32_t browser = c.r[psx::cpu::kA0];
  if (c.mem_r8(browser + kState) == kStateLoaded) {
    c.mem_w8(browser + kCountdown, 0); // "Load Completed" held 30 frames with nothing to wait on
  }
  reword(c, browser, kMessageText);
  reword(c, browser, kTopText);
  original(c, kDraw, "CardPages::draw");
}

void CardPages::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("CRD", kSlotPage, "CardPages::slotPage", slotPage);
  natives.declareOverlay("CRD", kFormatPage, "CardPages::formatPage", formatPage);
  natives.declareOverlay("CRD", kBuildList, "CardPages::buildList", buildList);
  natives.declareOverlay("CRD", kSaveList, "CardPages::saveList", saveList);
  natives.declareOverlay("CRD", kSaveConfirm, "CardPages::saveConfirm", saveConfirm);
  natives.declareOverlay("CRD", kLoadList, "CardPages::loadList", loadList);
  natives.declareOverlay("CRD", kLoadConfirm, "CardPages::loadConfirm", loadConfirm);
  natives.declareOverlay("CRD", kMessage, "CardPages::message", message);
  natives.declareOverlay("CRD", kDraw, "CardPages::draw", draw);
}

} // namespace tomba::scene

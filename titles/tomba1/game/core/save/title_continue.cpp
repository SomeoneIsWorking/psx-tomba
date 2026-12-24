#include "title_continue.h"

#include "context.h"
#include "core.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "guest_task_slots.h"
#include "options_menu.h"
#include "overlay_images.h"
#include "r3000.h"
#include "resumable_guest_call.h"
#include "save_file.h"

#include <lucent/log.h>

#include <array>
#include <vector>

namespace tomba1 {
namespace {

using psx::cpu::kRa;
using psx::cpu::kSp;

constexpr std::uint32_t kUpdatePadInput = 0x800223E0u;
constexpr std::uint32_t kPressed = 0x1F8001FCu; // this frame's new presses
constexpr std::uint16_t kLeft = 0x80u;
constexpr std::uint16_t kRight = 0x20u;
constexpr std::uint16_t kStart = 0x4008u; // Cross or Start
constexpr std::uint32_t kPlaySfx = 0x8001FFE8u;
constexpr std::uint32_t kTurnSfx = 8u;

constexpr std::uint32_t kCurrentTask = 0x1F8001D4u;
constexpr std::uint32_t kTitleTask = 0x80019844u;
constexpr std::uint32_t kGameMainTask = 0x8001A51Cu;
// The task record's words: the task state, its sub-state, the menu's input step, the load flag, the selection and the
// carousel's angle and target.
constexpr std::uint32_t kState = 0x48u;
constexpr std::uint32_t kSubState = 0x4Au;
constexpr std::uint32_t kStep = 0x4Cu;
constexpr std::uint32_t kSelection = 0x69u;
constexpr std::uint32_t kTarget = 0x6Bu;
constexpr std::uint16_t kTitleScreen = 4;
constexpr std::uint16_t kMenu = 3;
constexpr std::uint16_t kLoadSave = 2;   // gameMainTask's gameLoadSaveState
constexpr std::uint16_t kLoadStarts = 3; // its field start, after the card page

// OPTSUB00.
constexpr std::uint32_t kCarousel = 0x800E8E78u;
constexpr std::uint32_t kGlyphs = 0x800E95E4u;        // s16 glyph ids, 0 a space, -3 the end
constexpr std::uint32_t kGlyphPalettes = 0x800E9CFCu; // -> one palette byte per drawn glyph
constexpr std::uint32_t kDrawGlyph = 0x800E90CCu;     // (glyph, place, -1 flat in front or 4 on the ring, palette)
constexpr std::uint32_t kDrawString = 0x800E8B6Cu;    // (item, 0, 1, 1)
constexpr std::uint32_t kFont = 0x800E9348u;
constexpr std::uint32_t kLeftArrow = 0x800E9C9Cu; // -> string, then its palette at +0x64
constexpr std::uint32_t kRightArrow = 0x800E9CA0u;
constexpr std::uint32_t kArrowPalette = 0x64u;
constexpr std::int16_t kGlyphEnd = -3;
constexpr std::uint32_t kGlyphStep = 4u; // ring angle per glyph
constexpr std::uint32_t kFrameBytes = 0x40u;
constexpr std::uint32_t kItemAt = 0x10u; // {s16 x, y, tp, pad; string, font, palette}

// CONTINUE (glyph = letter - 'A' + 0x20), laid out as NEW GAME's run is before LOAD GAME: three spaces, the word, the
// rest of 18.
constexpr std::array<std::int16_t, 18> kContinueRun{
    0, 0, 0, 0x22, 0x2E, 0x2D, 0x33, 0x28, 0x2D, 0x34, 0x24, 0, 0, 0, 0, 0, 0, 0};
constexpr std::uint8_t kContinuePalette = 2; // one retail's USA words leave unused
// Each item's carousel angle: CONTINUE at NEW GAME's retail angle, the retail words' angles moved back by the run.
constexpr std::array<std::uint8_t, 4> kAngles{0xE4, 0x98, 0x64, 0x2C};
constexpr int kItems = static_cast<int>(kAngles.size());
// The arrows' x (0: none) per item: retail's, and NEW GAME's left one at LOAD GAME's, as both words start there.
struct Arrows {
  std::int16_t left;
  std::int16_t right;
};
constexpr std::array<Arrows, 4> kArrows{{{0, 0xCC}, {0x64, 0xCC}, {0x64, 0xD0}, {0x70, 0}}};
constexpr std::int16_t kArrowY = 0xA6;
constexpr std::int16_t kArrowPage = 6;

std::uint32_t signedWord(int value) {
  return static_cast<std::uint32_t>(static_cast<std::int16_t>(value));
}

// Retail's selection byte for an item: CONTINUE starts as LOAD GAME does.
std::uint8_t guestSelection(int item) {
  return static_cast<std::uint8_t>(item == 0 ? 1 : item - 1);
}

} // namespace

bool TitleContinue::installResident(const InstallOverride &install) {
  return install(kUpdatePadInput, "TitleContinue::padInput", padInput);
}

bool TitleContinue::installOverlay(const InstallOverride &install, std::uint64_t content) {
  return content != kTitleOverlay || install(kCarousel, "TitleContinue::carousel", carousel);
}

void TitleContinue::padInput(Core *core) {
  context(*core).padMode.beforeRead(*core);
  psx::cpu::callOriginalResumingToReturn(*core, "TitleContinue::padInput", kUpdatePadInput, core->r[kRa]);
  context(*core).padMode.afterRead(*core);
  context(*core).titleContinue.menuInput(*core);
  OptionsMenu::titleInput(*core);
}

void TitleContinue::menuInput(Core &core) {
  const std::uint32_t record = core.mem_r32(kCurrentTask);
  if (record == 0u || core.mem_r32(record + kTaskRecordEntry) != kTitleTask ||
      core.mem_r16(record + kState) != kTitleScreen || core.mem_r16(record + kSubState) < kMenu) {
    scanned_ = false;
    return;
  }
  if (core.mem_r16(record + kSubState) != kMenu) {
    return;
  }
  if (!scanned_) {
    scanned_ = true;
    file_ = SaveFile::newest(core);
    item_ = 0;
    armed_ = false;
  }
  if (!file_ || core.mem_r16(record + kStep) != 0u) {
    return;
  }
  const std::uint16_t pressed = core.mem_r16(kPressed);
  int moves = 0;
  if ((pressed & kLeft) != 0u && item_ > 0) {
    --item_;
    ++moves;
  }
  if ((pressed & kRight) != 0u && item_ < kItems - 1) {
    ++item_;
    ++moves;
  }
  core.mem_w16(kPressed, static_cast<std::uint16_t>(pressed & ~(kLeft | kRight)));
  core.mem_w8(record + kSelection, guestSelection(item_));
  core.mem_w8(record + kTarget, kAngles[static_cast<std::size_t>(item_)]);
  core.mem_w16(record + kStep, static_cast<std::uint16_t>(moves));
  for (int move = 0; move < moves; ++move) {
    psx::cpu::callGuestNow(core, "TitleContinue::menuInput", kPlaySfx, kTurnSfx);
  }
  armed_ = moves == 0 && item_ == 0 && (pressed & kStart) != 0u;
}

void TitleContinue::carousel(Core *core) {
  const TitleContinue &self = context(*core).titleContinue;
  if (!self.file_) {
    psx::cpu::callOriginalResumingToReturn(*core, "TitleContinue::carousel", kCarousel, core->r[kRa]);
    return;
  }
  self.draw(*core, core->r[4]);
}

// titleDrawMenuCarousel's walk over CONTINUE's run and retail's ring, then the selected item's arrows.
void TitleContinue::draw(Core &core, std::uint32_t angle) const {
  std::vector<std::int16_t> glyphs(kContinueRun.begin(), kContinueRun.end());
  for (std::uint32_t at = kGlyphs; static_cast<std::int16_t>(core.mem_r16(at)) != kGlyphEnd; at += 2u) {
    glyphs.push_back(static_cast<std::int16_t>(core.mem_r16(at)));
  }
  std::uint32_t palette = core.mem_r32(kGlyphPalettes);
  const psx::cpu::GuestFrameScope frame(core, core.r[kSp] - kFrameBytes);
  int place = -1;
  std::uint32_t at = angle;
  for (std::size_t index = 0; index < glyphs.size(); ++index, at += kGlyphStep) {
    const bool front = ((static_cast<std::int16_t>(at) + 0x20) & 0xFF) < 0x40;
    if (front && place == -1) {
      place = 0;
    }
    if (glyphs[index] != 0) {
      std::uint32_t colour = kContinuePalette;
      if (index >= kContinueRun.size()) {
        colour = core.mem_r8(palette++);
      }
      psx::cpu::callGuestNow(core,
                             "TitleContinue::draw",
                             kDrawGlyph,
                             signedWord(glyphs[index]),
                             front ? signedWord(place) : signedWord(static_cast<int>(at)),
                             front ? 0xFFFFFFFFu : 4u,
                             colour);
    }
    if (place >= 0) {
      ++place;
    }
  }
  if (core.mem_r16(core.mem_r32(kCurrentTask) + kStep) != 0u) {
    return;
  }
  const Arrows arrows = kArrows[static_cast<std::size_t>(item_)];
  const std::uint32_t item = core.r[kSp] + kItemAt;
  for (const auto [x, string] : {std::pair{arrows.left, kLeftArrow}, std::pair{arrows.right, kRightArrow}}) {
    if (x == 0) {
      continue;
    }
    core.mem_w16(item, static_cast<std::uint16_t>(x));
    core.mem_w16(item + 2u, static_cast<std::uint16_t>(kArrowY));
    core.mem_w16(item + 4u, static_cast<std::uint16_t>(kArrowPage));
    core.mem_w32(item + 8u, core.mem_r32(string));
    core.mem_w32(item + 0xCu, kFont);
    core.mem_w32(item + 0x10u, core.mem_r32(string + kArrowPalette));
    psx::cpu::callGuestNow(core, "TitleContinue::draw", kDrawString, item, 0u, 1u, 1u);
  }
}

void TitleContinue::beforeTasks(Core &core) {
  if (!armed_) {
    return;
  }
  for (std::size_t slot = 0; slot < kTaskSlotCount; ++slot) {
    const std::uint32_t record = taskRecordAddress(slot);
    if (context(core).tasks.entry(slot) != kGameMainTask || core.mem_r16(record + kState) != kLoadSave ||
        core.mem_r16(record + kSubState) != 0u) {
      continue;
    }
    armed_ = false;
    const auto file = SaveFile::read(core, *file_);
    if (file && SaveFile::load(core, *file)) {
      core.mem_w16(record + kSubState, kLoadStarts);
      lucent::info("continue", "{} loaded", SaveFile::name(*file_));
    } else {
      lucent::warn("continue", "{} did not load; the card page follows", SaveFile::name(*file_));
    }
    return;
  }
}

} // namespace tomba1

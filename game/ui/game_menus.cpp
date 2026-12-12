#include "ui/game_menus.h"

#include "core.h"
#include "core/engine/task_sm.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "input/pad_edges.h"
#include "native_dispatch.h"
#include "render/crop_layers.h"
#include "ui/arabic_patch.h"
#include "ui/font.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace tomba {
namespace {

constexpr std::uint32_t PauseMenu_step = 0x801084F8u;             // GAME
constexpr std::uint32_t GuestUiDraws_pauseMainPage = 0x8007EAE4u; // ()
constexpr std::uint32_t OptionsMenu_step = 0x8007B45Cu;           // ()
constexpr std::uint32_t OptionsMenu_drawFooter = 0x8007F078u;     // ()
constexpr std::uint32_t OptionsMenu_drawTop = 0x8007F104u;        // ()
constexpr std::uint32_t OptionsPage_pushBackdrop = 0x8007FC24u;   // ()
constexpr std::uint32_t Font_iconGlyphEmit = 0x80078988u;         // (x, y, 0, icons, bucket on the stack)
constexpr std::uint32_t UiSprite_drawFixedDef152 = 0x8007E998u;   // (x, y, attribute): the feather cursor
constexpr std::uint32_t UiSprite_quads = 0x8007E1B8u;             // (placement, definition, templates, attributes)
constexpr std::uint32_t SongSwitch_play = 0x80074BF8u;            // (mode): 0 the pause tone, 1 back
constexpr std::uint32_t ModeStateArm_arm = 0x8005082Cu;           // (0, 0, 0)

constexpr std::uint32_t g_MenuEntry = 0x800BF808u;         // u8, the open menu's cursor row
constexpr std::uint32_t g_PageGate = 0x1F800136u;          // u8, 2 holds the field draw off
constexpr std::uint32_t g_PauseMenuRows = 0x800A2854u;     // 3 string pointers: Options, Load data, Quit game
constexpr std::uint32_t g_PauseFramePieces = 0x800A58E8u;  // 9 s16 definition indices
constexpr std::uint32_t g_SpriteDefinitions = 0x80017334u; // definition index -> its s16
constexpr std::uint32_t g_UiTemplates = 0x800ECF58u;
constexpr std::uint32_t g_OptionsTitle = 0x800A2884u; // "Select Options"
constexpr std::uint32_t g_OptionsRows = 0x800A2888u;  // 4 string pointers: Messages, Sound, Screen adjust, Controls
constexpr std::uint32_t g_SelectHint = 0x800A28F4u;   // ":Select"
constexpr std::uint32_t g_SelectIcon = 0x800172ACu;   // the Cross icon's token string
constexpr std::uint32_t g_OptionsOnOff = 0x800A28D8u; // 2 string pointers: On, Off
constexpr std::uint32_t g_OptionsSlash = 0x800172F0u; // "/"

constexpr std::uint16_t kUp = 0x0010u;
constexpr std::uint16_t kDown = 0x0040u;
constexpr std::uint16_t kTriangle = 0x1000u;

constexpr int kCursorSound = 0x15;
constexpr int kConfirmSound = 0x11;
constexpr int kBackSound = 0x14;
constexpr int kBackPan = -9;

constexpr int kGlyph = 8;
constexpr int kCentreX = 0xA0;

// The pause page (GAME page 1) and the pages it opens.
constexpr std::uint8_t kPausePage = 1u;
constexpr std::uint8_t kPlayPage = 2u;
constexpr std::uint8_t kOptionsPage = 3u;
constexpr std::uint8_t kLoadPage = 4u;
constexpr std::uint8_t kFieldHeldOff = 2u;
constexpr int kPauseTop = 0x58;
constexpr int kPausePitch = 16;
constexpr std::size_t kRetailPauseRows = 3;

// The Options pages, by sm[0x50].
constexpr std::uint16_t kTopPage = 0u;
constexpr std::uint16_t kExtrasPage = 5u;
constexpr std::size_t kRetailOptionsRows = 4;
constexpr int kOptionsTop = 0x4C;
constexpr int kOptionsPitch = 0x18;
constexpr std::uint8_t kSelectedOption = 8u;
constexpr std::uint8_t kChosenValue = 3u;

// The Extras page, laid out as Controls (OptionsMenu_drawControls).
constexpr std::string_view kExtrasLabel = "Extras";
constexpr int kExtrasTitleX = 0x30;
constexpr int kExtrasTitleY = 0x20;
constexpr int kExtrasLeft = 0x40;
constexpr int kExtrasTop = 0x40;
constexpr int kExtrasCursorX = 0x2C;
constexpr int kValueRaise = 3;
constexpr int kFooterY = 200; // OptionsMenu_drawFooter's ":Return" and ":Exit"
constexpr int kLargeRowHeight = 16;
// Rows past a page's count go on the next Extras page, shown while the cursor is on one of them.
constexpr std::size_t kExtrasPageRows =
    static_cast<std::size_t>(((kFooterY - kLargeRowHeight - kValueRaise - kExtrasTop) / kOptionsPitch) + 1);
constexpr int kOnX = 0xC4;
constexpr int kSlashX = 0xE0;
constexpr int kOffX = 0xF4;

constexpr GuestFrameSpill kSpills[] = {{31, 0x5C}};
constexpr int kFrameBytes = 0x60;
constexpr std::uint32_t kAttributesAt = 0x10u; // u8 flags, u8 bucket, u16 CLUT/semi
constexpr std::uint32_t kPlaceAt = 0x18u;      // s16 x, y, w, h
constexpr std::uint32_t kTextAt = 0x20u;       // a row's text, NUL-ended
constexpr std::size_t kMaxText = 0x3Bu - kTextAt;

void sound(Core &core, int id, int pan = 0) {
  eng(&core).sfx.trigger({.id = id, .pan = pan, .pitchBend = 0});
}

bool replaying(Core &core) {
  return sessionOf(&core).drawReplay.frame().replaying().has_value();
}

std::uint8_t entry(Core &core, std::size_t rows) {
  return static_cast<std::uint8_t>(std::min<std::size_t>(core.mem_r8(g_MenuEntry), rows - 1u));
}

// With the Arabic translation (ui/arabic_patch.h), the port's own menu strings in Arabic, encoded as the Arabic patch's
// string bytes (its glyph table index + 0x20, letters in their contextual forms, logical order). The patch draws a
// string right to left only when it lies in MAIN's string area or starts with byte 0x05, so these strings start with
// 0x05.
struct ArabicText {
  std::string_view english;
  std::string_view arabic;
};
constexpr ArabicText kArabicStrings[] = {
#include "arabic_menu_strings.inc"
};

std::string_view localized(std::string_view text) {
  if (arabic_patch::active()) {
    for (const ArabicText &entry : kArabicStrings) {
      if (entry.english == text) {
        return entry.arabic;
      }
    }
  }
  return text;
}

// A row's text: retail's string at a pointer slot in MAIN, or the port's own.
struct RowText {
  std::uint32_t retail = 0; // the slot holding retail's string pointer; 0 for a port row
  std::string_view port;

  std::size_t length(Core &core) const {
    if (retail == 0u) {
      return localized(port).size();
    }
    std::size_t n = 0;
    for (const std::uint32_t text = core.mem_r32(retail); core.mem_r8(text + static_cast<std::uint32_t>(n)) != 0u;) {
      ++n;
    }
    return n;
  }

  // The row's width in pixels: retail's 8 a character, or the Arabic patch's own measure (Str_length, which it
  // rewrote to add up each glyph's advance).
  int width(Core &core) const {
    if (!arabic_patch::active()) {
      return static_cast<int>(length(core)) * kGlyph;
    }
    std::uint32_t text = 0;
    if (retail != 0u) {
      text = core.mem_r32(retail);
    } else {
      std::string_view shown = localized(port).substr(0, kMaxText);
      if (!shown.empty() && shown.front() == '\x05') {
        shown.remove_prefix(1); // the right-to-left marker is not measured
      }
      text = core.r[psx::cpu::kSp] + kTextAt;
      for (std::size_t i = 0; i < shown.size(); ++i) {
        core.mem_w8(text + static_cast<std::uint32_t>(i), static_cast<std::uint8_t>(shown[i]));
      }
      core.mem_w8(text + static_cast<std::uint32_t>(shown.size()), 0u);
    }
    psx::cpu::callGuestNow(core, "GameMenus::rowWidth", 0x80079528u, text);
    return static_cast<int>(core.r[2]);
  }

  void draw(Core &core, int x, int y, std::uint32_t colour) const {
    const std::uint32_t sp = core.r[psx::cpu::kSp];
    Font::TextBoxArgs args{.x = x, .y = y, .w = static_cast<std::int32_t>(colour), .str = 0u, .color = 0u};
    if (retail != 0u) {
      args.str = core.mem_r32(retail);
      Font::drawText(&core, args);
      return;
    }
    args.str = sp + kTextAt;
    Font::drawString(&core, args, localized(port).substr(0, kMaxText), Font::Size::Large);
  }
};

// MenuText_centredColumn: each row centred on the screen, and the column's left edge 16 pixels left of the widest.
template <std::size_t N> int centredColumn(Core &core, std::span<const RowText> rows, std::array<int, N> &xs) {
  int left = kCentreX;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    xs[i] = arabic_patch::active() ? kCentreX - (rows[i].width(core) / 2)
                                   : kCentreX - (static_cast<int>(rows[i].length(core) / 2u) * kGlyph);
    left = std::min(left, xs[i]);
  }
  return left - 16;
}

void cursor(Core &core, int x, int rowY, std::uint32_t attribute) {
  psx::cpu::callGuestNow(core,
                         "GameMenus::cursor",
                         UiSprite_drawFixedDef152,
                         static_cast<std::uint32_t>(x),
                         static_cast<std::uint32_t>(rowY + 4),
                         attribute);
}

// ---- The pause menu ----

struct PauseRow {
  RowText text;
  bool (*shown)(Core &) = nullptr; // a port row: shown while true
  void (*act)(Core &) = nullptr;   // a port row: Cross, then back to play
};

bool charlesJoined(Core &core) {
  return eng(&core).charles.joined();
}

void dropOutCharles(Core &core) {
  eng(&core).charles.dropOut();
}

constexpr std::array<PauseRow, 4> kPauseRows{{
    {.text = {.retail = g_PauseMenuRows}},
    {.text = {.retail = g_PauseMenuRows + 4u}},
    {.text = {.retail = g_PauseMenuRows + 8u}},
    {.text = {.port = "Drop out Charles"}, .shown = charlesJoined, .act = dropOutCharles},
}};

struct PauseRows {
  std::array<const PauseRow *, kPauseRows.size()> rows{};
  std::array<RowText, kPauseRows.size()> text{};
  std::size_t count = 0;
};

PauseRows shownPauseRows(Core &core) {
  PauseRows shown;
  for (const PauseRow &row : kPauseRows) {
    if (row.shown == nullptr || row.shown(core)) {
      shown.rows[shown.count] = &row;
      shown.text[shown.count] = row.text;
      ++shown.count;
    }
  }
  return shown;
}

// The nine frame pieces of GuestUiDraws_pauseMainPage, sized for three rows; `grow` is the height past them.
void pauseFrame(Core &core, int left, int grow) {
  const std::uint32_t sp = core.r[psx::cpu::kSp];
  const std::uint32_t place = sp + kPlaceAt;
  const std::uint32_t attributes = sp + kAttributesAt;
  const int leftEdge = left - 14;
  const int rightEdge = 0x148 - left;
  const int span = 0x146 - (left * 2);
  struct Piece {
    int x, y, w, h;
  };
  const std::array<Piece, 9> pieces{{
      {leftEdge, 0x5C, 0, 0},
      {leftEdge, 0x84 + grow, 0, 0},
      {rightEdge, 0x5C, 0, 0},
      {rightEdge, 0x84 + grow, 0, 0},
      {leftEdge, 0x67, 0, 0x18 + grow},
      {rightEdge, 0x67, 0, 0x18 + grow},
      {left - 4, 0x51, span, 0},
      {left - 4, 0x8F + grow, span, 0},
      {left - 4, 0x54, span, 0x40 + grow},
  }};
  core.mem_w8(attributes, 0u);
  core.mem_w8(attributes + 1u, 1u);
  core.mem_w16(attributes + 2u, 0x8000u);
  for (std::size_t i = 0; i < pieces.size(); ++i) {
    core.mem_w16(place, static_cast<std::uint16_t>(pieces[i].x));
    core.mem_w16(place + 2u, static_cast<std::uint16_t>(pieces[i].y));
    core.mem_w16(place + 4u, static_cast<std::uint16_t>(pieces[i].w));
    core.mem_w16(place + 6u, static_cast<std::uint16_t>(pieces[i].h));
    const auto index = static_cast<std::int16_t>(core.mem_r16(g_PauseFramePieces + static_cast<std::uint32_t>(i * 2u)));
    const std::uint32_t definition = core.mem_r32(g_SpriteDefinitions + static_cast<std::uint32_t>(index * 4));
    psx::cpu::callGuestNow(
        core, "GameMenus::pauseFrame", UiSprite_quads, place, definition, core.mem_r32(g_UiTemplates), attributes);
  }
}

// ---- The Options pages ----

constexpr std::array<RowText, kRetailOptionsRows + 1u> kOptionsRows{{
    {.retail = g_OptionsRows},
    {.retail = g_OptionsRows + 4u},
    {.retail = g_OptionsRows + 8u},
    {.retail = g_OptionsRows + 12u},
    {.port = kExtrasLabel},
}};

} // namespace

void GameMenus::pauseDraw(Core *c) {
  Core &core = *c;
  GuestFrame<kFrameBytes, 1> frame(c, kSpills);
  const PauseRows shown = shownPauseRows(core);
  const std::uint8_t selected = entry(core, shown.count);
  std::array<int, kPauseRows.size()> xs{};
  const int left = centredColumn(core, std::span<const RowText>(shown.text.data(), shown.count), xs);
  for (std::size_t i = 0; i < shown.count; ++i) {
    shown.text[i].draw(core, xs[i], kPauseTop + (static_cast<int>(i) * kPausePitch), i == selected ? 2u : 0u);
  }
  cursor(core, left, kPauseTop + (selected * kPausePitch), 1u);
  pauseFrame(core, left, static_cast<int>(shown.count - kRetailPauseRows) * kPausePitch);
}

void GameMenus::pauseStep(Core *c) {
  Core &core = *c;
  psx::cpu::callGuestNow(core, __func__, GuestUiDraws_pauseMainPage);
  if (replaying(core)) {
    return;
  }
  const PauseRows shown = shownPauseRows(core);
  std::uint8_t row = entry(core, shown.count);
  core.mem_w8(g_MenuEntry, row);
  const std::uint16_t pressed = core.mem_r16(PadEdges::kPressed);
  TaskSm sm(c);
  if ((pressed & kUp) != 0u) {
    if (row == 0u) {
      return;
    }
    core.mem_w8(g_MenuEntry, row - 1u);
    sound(core, kCursorSound);
    return;
  }
  if ((pressed & kDown) != 0u) {
    if (row + 1u >= shown.count) {
      return;
    }
    core.mem_w8(g_MenuEntry, row + 1u);
    sound(core, kCursorSound);
    return;
  }
  if ((pressed & (PadEdges::kStart | PadEdges::kCircle)) != 0u) {
    sm.setF6b(kPlayPage);
    psx::cpu::callGuestNow(core, __func__, SongSwitch_play, 1u);
    return;
  }
  if ((pressed & PadEdges::kCross) == 0u) {
    return;
  }
  const PauseRow &chosen = *shown.rows[row];
  if (chosen.act != nullptr) {
    chosen.act(core);
    lucent::info("game-menus", "pause: {}", chosen.text.port);
    sm.setF6b(kPlayPage);
    psx::cpu::callGuestNow(core, __func__, SongSwitch_play, 1u);
    sound(core, kConfirmSound);
    return;
  }
  const auto page = static_cast<std::uint8_t>(row + kOptionsPage);
  sm.setF6b(page);
  sm.setS50(0u);
  if (page == kOptionsPage) {
    core.mem_w8(g_MenuEntry, 0u);
  } else {
    core.mem_w8(g_MenuEntry, page != kLoadPage ? 1u : 0u);
    psx::cpu::callGuestNow(core, __func__, ModeStateArm_arm, 0u, 0u, 0u);
  }
  core.mem_w8(g_PageGate, kFieldHeldOff);
  sound(core, kConfirmSound);
}

void GameMenus::optionsTopDraw(Core *c) {
  Core &core = *c;
  GuestFrame<kFrameBytes, 1> frame(c, kSpills);
  core.mem_w32(core.r[psx::cpu::kSp] + 16u, 0u);
  psx::cpu::callGuestNow(core, __func__, Font_iconGlyphEmit, 0x26u, 200u, 0u, g_SelectIcon);
  Font::drawTextSmall(c, {.x = 0x32, .y = 200, .w = 6, .str = core.mem_r32(g_SelectHint), .color = 0u});
  Font::drawText(c, {.x = 0x20, .y = 0x20, .w = 0, .str = core.mem_r32(g_OptionsTitle), .color = 0u});
  const std::uint8_t selected = entry(core, kOptionsRows.size());
  std::array<int, kOptionsRows.size()> xs{};
  const int left = centredColumn(core, std::span<const RowText>(kOptionsRows), xs);
  for (std::size_t i = 0; i < kOptionsRows.size(); ++i) {
    kOptionsRows[i].draw(
        core, xs[i], kOptionsTop + (static_cast<int>(i) * kOptionsPitch), i == selected ? kSelectedOption : 0u);
  }
  cursor(core, left, kOptionsTop + (selected * kOptionsPitch), 0u);
  psx::cpu::callGuestNow(core, __func__, OptionsPage_pushBackdrop);
}

void GameMenus::extrasDraw(Core &core) {
  GuestFrame<kFrameBytes, 1> frame(&core, kSpills);
  const std::span<const psx::game::TitleIntSetting> rows = ModSettings::extras();
  const RowText title{.port = kExtrasLabel};
  title.draw(core, kExtrasTitleX, kExtrasTitleY, 0u);
  const std::uint8_t selected = entry(core, rows.size());
  const std::size_t first = selected - (selected % kExtrasPageRows);
  for (std::size_t i = first; i < std::min(rows.size(), first + kExtrasPageRows); ++i) {
    const int y = kExtrasTop + (static_cast<int>(i - first) * kOptionsPitch);
    const RowText label{.port = rows[i].label};
    label.draw(core, kExtrasLeft, y, i == selected ? kSelectedOption : 0u);
    if (rows[i].labels.empty()) {
      const std::string value = rows[i].text();
      const RowText number{.port = value};
      number.draw(core, kOnX, y + kValueRaise, kChosenValue);
      continue;
    }
    Font::drawText(&core, {.x = kSlashX, .y = y + kValueRaise, .w = 0, .str = g_OptionsSlash, .color = 0u});
    const bool on = rows[i].on();
    const RowText onText{.retail = g_OptionsOnOff};
    const RowText offText{.retail = g_OptionsOnOff + 4u};
    onText.draw(core, kOnX, y + kValueRaise, on ? kChosenValue : 0u);
    offText.draw(core, kOffX, y + kValueRaise, on ? 0u : kChosenValue);
  }
  cursor(core, kExtrasCursorX, kExtrasTop + (static_cast<int>(selected - first) * kOptionsPitch), 0u);
  psx::cpu::callGuestNow(core, __func__, OptionsPage_pushBackdrop);
}

// Retail's value pages: Circle back to page 0 on the page's own row, Up/Down move, Left/Right step and clamp.
void GameMenus::extrasStep(Core &core, bool replay) {
  psx::cpu::callGuestNow(core, __func__, OptionsMenu_drawFooter);
  extrasDraw(core);
  if (replay) {
    return;
  }
  const std::span<const psx::game::TitleIntSetting> rows = ModSettings::extras();
  const std::uint16_t pressed = core.mem_r16(PadEdges::kPressed);
  const std::uint8_t row = entry(core, rows.size());
  core.mem_w8(g_MenuEntry, row);
  if ((pressed & PadEdges::kCircle) != 0u) {
    sound(core, kBackSound, kBackPan);
    TaskSm(&core).setS50(kTopPage);
    core.mem_w8(g_MenuEntry, static_cast<std::uint8_t>(kExtrasPage - 1u));
    return;
  }
  if ((pressed & kUp) != 0u) {
    if (row != 0u) {
      core.mem_w8(g_MenuEntry, row - 1u);
      sound(core, kCursorSound);
    }
    return;
  }
  if ((pressed & kDown) != 0u) {
    if (row + 1u < rows.size()) {
      core.mem_w8(g_MenuEntry, row + 1u);
      sound(core, kCursorSound);
    }
    return;
  }
  const psx::game::TitleIntSetting &setting = rows[row];
  // On is an on/off row's left choice, Off its right; a number steps down on Left and up on Right. Both hold at
  // their ends.
  const int dir = ((pressed & PadEdges::kRight) != 0u ? 1 : 0) - ((pressed & PadEdges::kLeft) != 0u ? 1 : 0);
  const long value = setting.range.clamp(setting.var->get());
  const long next = setting.range.clamp(value + ((setting.labels.empty() ? dir : -dir) * setting.range.step));
  if (next == value) {
    return;
  }
  setting.var->set(next, psx::config::Layer::Value);
  core.game->mods.save();
  lucent::info("game-menus", "{} {}", setting.id, setting.text());
  sound(core, kCursorSound);
}

void GameMenus::optionsStep(Core *c) {
  Core &core = *c;
  const bool replay = replaying(core);
  const std::uint16_t pressed = core.mem_r16(PadEdges::kPressed);
  TaskSm sm(c);
  if (sm.s50() == kExtrasPage && (replay || (pressed & kTriangle) == 0u)) {
    extrasStep(core, replay);
    return;
  }
  // Page 0 refuses Down past Controls; Down there moves to Extras after the guest's step drew the page. Cross on
  // Extras opens page entry + 1, the Extras page, through the guest's own step.
  const bool toExtras = !replay && sm.s50() == kTopPage && core.mem_r8(g_MenuEntry) == kRetailOptionsRows - 1u &&
                        (pressed & kDown) != 0u &&
                        (pressed & (kTriangle | PadEdges::kCircle | PadEdges::kCross | kUp)) == 0u;
  psx::cpu::callOriginalToReturn(core, OptionsMenu_step, psx::cpu::ExecutionBudget::currentTurn(core), __func__);
  if (toExtras) {
    core.mem_w8(g_MenuEntry, static_cast<std::uint8_t>(kRetailOptionsRows));
    sound(core, kCursorSound);
  }
}

void GameMenus::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("GAME", PauseMenu_step, "GameMenus::pauseStep", pauseStep);
  natives.declare(GuestUiDraws_pauseMainPage, "GameMenus::pauseDraw", render::uiDraw<pauseDraw>);
  natives.declare(OptionsMenu_step, "GameMenus::optionsStep", optionsStep);
  natives.declare(OptionsMenu_drawTop, "GameMenus::optionsTopDraw", optionsTopDraw);
}

} // namespace tomba

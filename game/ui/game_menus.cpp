#include "ui/game_menus.h"

#include "core.h"
#include "core/engine/task_sm.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "game.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "input/pad_edges.h"
#include "native_dispatch.h"
#include "render/crop_layers.h"
#include "ui/font.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace tomba {
namespace {

constexpr std::uint32_t PauseMenu_step = 0x801084F8u;             // GAME
constexpr std::uint32_t GuestUiDraws_pauseMainPage = 0x8007EAE4u; // ()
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

constexpr std::uint16_t kUp = 0x0010u;
constexpr std::uint16_t kDown = 0x0040u;

constexpr int kCursorSound = 0x15;
constexpr int kConfirmSound = 0x11;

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

// A row's text: retail's string at a pointer slot in MAIN, or the port's own.
struct RowText {
  std::uint32_t retail = 0; // the slot holding retail's string pointer; 0 for a port row
  std::string_view port;

  std::size_t length(Core &core) const {
    if (retail == 0u) {
      return core.game->playerMods.text(port).size();
    }
    std::size_t n = 0;
    for (const std::uint32_t text = core.mem_r32(retail); core.mem_r8(text + static_cast<std::uint32_t>(n)) != 0u;) {
      ++n;
    }
    return n;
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
    Font::drawString(&core, args, core.game->playerMods.text(port).substr(0, kMaxText), Font::Size::Large);
  }
};

// MenuText_centredColumn: each row centred on the screen, and the column's left edge 16 pixels left of the widest.
template <std::size_t N> int centredColumn(Core &core, std::span<const RowText> rows, std::array<int, N> &xs) {
  int left = kCentreX;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    xs[i] = kCentreX - (static_cast<int>(rows[i].length(core) / 2u) * kGlyph);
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

} // namespace

void GameMenus::pauseDraw(Core *c) {
  Core &core = *c;
  if (optionsOpen(core)) {
    return; // the port's menu is see-through, and its rows would stand over these
  }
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
  if (page == kOptionsPage) {
    sound(core, kConfirmSound);
    openOptions(core); // over the pause menu, which is there again when it closes
    return;
  }
  sm.setF6b(page);
  sm.setS50(0u);
  core.mem_w8(g_MenuEntry, page != kLoadPage ? 1u : 0u);
  psx::cpu::callGuestNow(core, __func__, ModeStateArm_arm, 0u, 0u, 0u);
  core.mem_w8(g_PageGate, kFieldHeldOff);
  sound(core, kConfirmSound);
}

void GameMenus::openOptions(Core &core) {
  core.game->rml_overlay.setVisible(true);
  lucent::info("game-menus", "options: the port's menu");
}

bool GameMenus::optionsOpen(Core &core) {
  return core.game->rml_overlay.visible();
}

void GameMenus::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("GAME", PauseMenu_step, "GameMenus::pauseStep", pauseStep);
  natives.declare(GuestUiDraws_pauseMainPage, "GameMenus::pauseDraw", render::uiDraw<pauseDraw>);
}

} // namespace tomba

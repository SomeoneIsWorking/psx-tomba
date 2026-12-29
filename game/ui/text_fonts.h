// game/ui/text_fonts.h — Tomba! 2's text fonts (tomba2-decomp `docs/notes/text-fonts.md`) as psxport draws them
// from outline fonts (plan 0207).
//
// All three lie on the 4bpp page at (960, 256), DR_TPAGE 0x1F. The 8x16 font from v 40 and the 8x8 font from v 0 are
// 32 cells a row, cell = ASCII - 0x20 (Font::glyphEmit through drawText and drawTextSmall; DialogGlyphs::emit, whose
// codes are ASCII - 0x20; Font::iconGlyphEmit's full-width codes on the 8x8 font). Each starts its fourth row with
// the circle, cross, triangle and square buttons. The 16x16 icons from v 120, 16 a row, start with the same four
// (DialogGlyphs::emit's wide codes 0x60 on, DialogGlyphs::prompt, the menus' UiSprite::compose prompt bars). The
// buttons are ringed in several colours, so under a PlayStation pad they keep their bitmaps. Glyphs are CLUT index 1
// with indices 3 to 5 at their edges, over a shadow in index 6 one texel right and below; a cell the tables leave out
// draws its bitmap. The letters are typeset in Fredoka Regular at its widest on the bitmaps' cap line and baseline.
// The letter fonts' symbol cells (the token table's 0x64-0x98, and ASCII 0x2A drawn as the reference mark) come from
// Noto Sans JP; a cell filled in a second colour keeps its bitmap, as do the diagonal arrows and the nested squares,
// which the face has no shape for.
//
// The title menu's labels (tomba2-decomp `docs/notes/ui-panel-builders.md`) are lettering, not a font: each a sprite
// definition's one piece on the 4bpp page at (832, 256), DR_TPAGE 0x1D, white shading into the label's colour down
// each letter (indices 0xA to 0xE) inside a dark rim (0xF) that carries a shadow one texel right and below. Each is
// drawn as one word of Sniglet ExtraBold in that style, through the label's own CLUT. Continue has no label of its own:
// it is drawn from retail's Start Game definition (0x90), whose list the port no longer shows, lettered "Continue".
// The words pre-drawn on the text page and Game Over! are the same lettering.
#pragma once

#include "host_input.h"
#include "outline_text.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tomba::text_fonts {

using psx::present::OutlineFace;
using psx::present::OutlineGlyph;
using psx::present::OutlineGrid;

enum Font : std::uint8_t {
  kText,     // 8x16
  kSmall,    // 8x8
  kIcons,    // 16x16
  kLabels,   // the title menu's labels
  kGauge,    // the vitality gauge's numbers
  kPanels,   // Items, Event, Status, Help, Load and Save
  kPopups,   // the AP popup's digits and Full!!
  kGameOver, // Game Over!
};

inline constexpr psx::gpu::TexPage kPage{.x = 960, .y = 256, .depth = psx::gpu::TexDepth::Indexed4};

inline constexpr OutlineGrid kTextGrid{.v = 40, .cellWidth = 8, .cellHeight = 16, .columns = 32};
inline constexpr OutlineGrid kSmallGrid{.cellWidth = 8, .cellHeight = 8, .columns = 32};
inline constexpr OutlineGrid kIconGrid{.v = 120, .cellWidth = 16, .cellHeight = 16, .columns = 16};

// The first cell of each font's button row.
inline constexpr int kLetterButtons = 0x60;
inline constexpr int kIconButtons = 0;

inline constexpr std::array<std::uint16_t, 4> kButtons{
    psx::input::kButtonCircle, psx::input::kButtonCross, psx::input::kButtonTriangle, psx::input::kButtonSquare};

// ASCII 0x21 to 0x7E: 0x5C is drawn as the yen sign, 0x2A as the reference mark; 0x5F is blank in the 8x16 font.
// The l is a plain bar as in the bitmaps, which the face has as its I: the face's own l has a foot and reads as an L.
inline constexpr std::size_t kLetters = 0x7E - 0x20;

struct SymbolCell {
  int cell = 0;
  char32_t codepoint = 0;
};

// The symbol cells both letter fonts draw in one colour.
inline constexpr std::array<SymbolCell, 38> kSymbols{{
    {0x6C, U'、'}, {0x6D, U'。'}, {0x6E, U'，'}, {0x6F, U'ー'}, {0x70, U'‐'}, {0x71, U'＼'}, {0x72, U'〜'},
    {0x73, U'…'},  {0x74, U'‥'},  {0x75, U'‘'},  {0x76, U'’'},  {0x77, U'“'}, {0x78, U'”'},  {0x79, U'「'},
    {0x7A, U'」'}, {0x7B, U'☆'},  {0x7C, U'★'},  {0x7F, U'○'},  {0x80, U'●'}, {0x81, U'◎'},  {0x83, U'◆'},
    {0x85, U'■'},  {0x87, U'▲'},  {0x89, U'▼'},  {0x8A, U'♪'},  {0x8B, U'♂'}, {0x8C, U'♀'},  {0x8D, U'℃'},
    {0x8E, U'※'},  {0x8F, U'『'}, {0x90, U'』'}, {0x91, U'♦'},  {0x92, U'♣'}, {0x93, U'♥'},  {0x94, U'♠'},
    {0x95, U'⁉'},  {0x96, U'‼'},  {0x97, U'©'},
}};
// The cells the 8x8 font draws hollow and the 8x16 font fills in a second colour: the arrows (white arrows, as drawn),
// ◇ □ △ ▽.
inline constexpr std::array<SymbolCell, 8> kHollowSymbols{{
    {0x64, U'⇨'},
    {0x65, U'⇦'},
    {0x66, U'⇧'},
    {0x67, U'⇩'},
    {0x82, U'◇'},
    {0x84, U'□'},
    {0x86, U'△'},
    {0x88, U'▽'},
}};

template <std::size_t Hollow>
constexpr std::array<OutlineGlyph, kLetters + kButtons.size() + kSymbols.size() + Hollow>
letterGlyphs(const OutlineGrid &grid) {
  std::array<OutlineGlyph, kLetters + kButtons.size() + kSymbols.size() + Hollow> glyphs{};
  std::size_t at = 0;
  for (char32_t ascii = 0x21; ascii <= 0x7E; ascii++) {
    const int cell = static_cast<int>(ascii) - 0x20;
    glyphs[at++] = ascii == U'*'    ? grid.glyph(cell, U'※', OutlineFace::Symbol)
                   : ascii == U'\\' ? grid.glyph(cell, U'¥')
                   : ascii == U'l'  ? grid.glyph(cell, U'I')
                                    : grid.glyph(cell, ascii);
  }
  for (std::size_t b = 0; b < kButtons.size(); b++) {
    glyphs[at++] = grid.button(kLetterButtons + static_cast<int>(b), kButtons[b], true);
  }
  for (const SymbolCell &symbol : kSymbols) {
    glyphs[at++] = grid.glyph(symbol.cell, symbol.codepoint, OutlineFace::Symbol);
  }
  for (std::size_t h = 0; h < Hollow; h++) {
    glyphs[at++] = grid.glyph(kHollowSymbols.at(h).cell, kHollowSymbols.at(h).codepoint, OutlineFace::Symbol);
  }
  return glyphs;
}

// The icon font's arrows after its buttons, right, left, up and down: a grey fill (index 4) in a white rim (index 1),
// lettered from PromptFont's solid arrows.
inline constexpr int kIconArrows = 4;
inline constexpr std::uint16_t kArrowInk = 15;
inline constexpr std::array<std::u32string_view, 4> kArrows{U"→", U"←", U"↑", U"↓"};
inline constexpr psx::present::OutlineLettering kArrowLettering{
    .fillFirst = 4, .fillCount = 1, .rimIndex = 1, .rimWidth = 1.0};

constexpr std::array<OutlineGlyph, kButtons.size() + kArrows.size()> iconGlyphs() {
  std::array<OutlineGlyph, kButtons.size() + kArrows.size()> glyphs{};
  for (std::size_t b = 0; b < kButtons.size(); b++) {
    glyphs[b] = kIconGrid.button(kIconButtons + static_cast<int>(b), kButtons[b], true);
  }
  for (std::size_t a = 0; a < kArrows.size(); a++) {
    OutlineGlyph arrow = kIconGrid.glyph(kIconArrows + static_cast<int>(a), 0, OutlineFace::Prompt);
    arrow.text = kArrows[a];
    arrow.width = kArrowInk; // the bitmap's ink, its shadow included
    arrow.height = kArrowInk;
    glyphs[kButtons.size() + a] = arrow;
  }
  return glyphs;
}

inline constexpr auto kTextGlyphs = letterGlyphs<0>(kTextGrid);
inline constexpr auto kSmallGlyphs = letterGlyphs<kHollowSymbols.size()>(kSmallGrid);
inline constexpr auto kIconGlyphs = iconGlyphs();

// The CLUT index of the icon font's mid grey, which reads on both the parchment and the dark panels.
inline constexpr int kButtonInk = 4;
inline constexpr std::array<int, 1> kShadowIndices{6};
inline constexpr std::array<int, 3> kEdgeIndices{3, 4, 5};

constexpr psx::present::OutlineFont font(std::span<const OutlineGlyph> glyphs,
                                         const psx::present::OutlineLettering &lettering = {}) {
  return {.page = kPage,
          .glyphs = glyphs,
          .textFace = "Fredoka.ttf",
          .weight = 400,
          .stretch = 125,
          .symbolFace = "NotoSansJP-Symbols.ttf",
          .typeset = true,
          .shadowIndices = kShadowIndices,
          .edgeIndices = kEdgeIndices,
          .shadowX = 1,
          .shadowY = 1,
          .buttonInk = kButtonInk,
          .lettering = lettering};
}

// Continue, New Game, Load Game and Options: sprite definitions 0x90, 0x8E, 0x8F and 0x91.
inline constexpr std::array<OutlineGlyph, 4> kLabelGlyphs{{
    {.u = 0, .v = 17, .width = 96, .height = 16, .text = U"Continue"},
    {.u = 0, .v = 1, .width = 80, .height = 16, .text = U"NewGame"},
    {.u = 80, .v = 1, .width = 88, .height = 16, .text = U"LoadGame"},
    {.u = 168, .v = 1, .width = 72, .height = 16, .text = U"Options"},
}};

// The lettering of the pre-drawn words: a white or bright top shading down through 0xA to 0xE inside a dark rim, 0xF,
// that carries a shadow one texel right and below.
inline constexpr psx::present::OutlineLettering kWordLettering{
    .fillFirst = 0xA, .fillCount = 5, .rimIndex = 0xF, .rimWidth = 1.0, .lean = 0.08, .gloss = 1.8};

constexpr psx::present::OutlineFont wordFont(const psx::gpu::TexPage &page, std::span<const OutlineGlyph> glyphs) {
  return {.page = page,
          .glyphs = glyphs,
          .textFace = "Sniglet-ExtraBold.ttf",
          .shadowX = 1,
          .shadowY = 1,
          .lettering = kWordLettering};
}

// The pause menu's tabs and the memory card pages' captions, over their ink on the text page.
inline constexpr std::array<OutlineGlyph, 6> kPanelGlyphs{{
    {.u = 1, .v = 176, .width = 52, .height = 15, .text = U"Items"},
    {.u = 60, .v = 176, .width = 57, .height = 15, .text = U"Event"},
    {.u = 122, .v = 176, .width = 59, .height = 15, .text = U"Status"},
    {.u = 186, .v = 176, .width = 43, .height = 15, .text = U"Help"},
    {.u = 3, .v = 208, .width = 41, .height = 15, .text = U"Load"},
    {.u = 51, .v = 208, .width = 44, .height = 15, .text = U"Save"},
}};

// The popup art on the text page from v 192: the AP popup's plus and digits and Full in gold, its marks in blue, in
// the art's own marker hand (PopupHand.ttf, drawn by tools/art/popup_font.py). Every stroke is bright with an orange
// edge; how far a glyph falls to orange at its foot is its own.
constexpr psx::present::OutlineLettering popupGold(double fall) {
  return {.fillFirst = 1, .fillCount = 5, .rimIndex = 7, .rimWidth = 1.0, .gloss = 1.7, .fall = fall, .bevel = 0.75};
}
inline constexpr psx::present::OutlineLettering kPopupGold = popupGold(0.1);
inline constexpr psx::present::OutlineLettering kPopupShaded = popupGold(0.35);
inline constexpr psx::present::OutlineLettering kPopupFalling = popupGold(0.75);
inline constexpr psx::present::OutlineLettering kPopupBlue{
    .fillFirst = 8, .fillCount = 2, .rimIndex = 0xA, .rimWidth = 1.0, .gloss = 1.7, .fall = 0.4, .bevel = 0.75};
inline constexpr std::array<OutlineGlyph, 13> kPopupGlyphs{{
    {.u = 2, .v = 194, .width = 12, .height = 12, .text = U"+", .lettering = &kPopupFalling},
    {.u = 16, .v = 193, .width = 7, .height = 14, .text = U"1", .lettering = &kPopupFalling},
    {.u = 26, .v = 193, .width = 10, .height = 14, .text = U"2"},
    {.u = 43, .v = 193, .width = 9, .height = 14, .text = U"3", .lettering = &kPopupShaded},
    {.u = 58, .v = 193, .width = 10, .height = 14, .text = U"4", .lettering = &kPopupShaded},
    {.u = 75, .v = 193, .width = 9, .height = 14, .text = U"5", .lettering = &kPopupShaded},
    {.u = 91, .v = 193, .width = 8, .height = 14, .text = U"6", .lettering = &kPopupShaded},
    {.u = 107, .v = 193, .width = 9, .height = 14, .text = U"7", .lettering = &kPopupFalling},
    {.u = 123, .v = 193, .width = 9, .height = 14, .text = U"8", .lettering = &kPopupShaded},
    {.u = 139, .v = 193, .width = 9, .height = 14, .text = U"9", .lettering = &kPopupShaded},
    {.u = 155, .v = 194, .width = 9, .height = 12, .text = U"0"},
    {.u = 169, .v = 193, .width = 19, .height = 14, .text = U"\uE000", .lettering = &kPopupFalling}, // Full
    {.u = 188, .v = 193, .width = 11, .height = 14, .text = U"\uE001", .lettering = &kPopupBlue},    // !!
}};

// The vitality gauge's numbers (tomba2-decomp `docs/notes/vitality-gauge.md`): 16x16 cells on the 4bpp page at
// (384, 0), 0 to 15 at u 16n and 16 at (216, 16), each lettered in Fredoka Medium over its ink in its family's fill
// run inside a dark rim.
inline constexpr psx::gpu::TexPage kSpritePage{.x = 384, .y = 0, .depth = psx::gpu::TexDepth::Indexed4};
inline constexpr psx::present::OutlineLettering kGaugeRed{
    .fillFirst = 13, .fillCount = 2, .rimIndex = 12, .rimWidth = 1.0, .gloss = 1.8};
inline constexpr psx::present::OutlineLettering kGaugeGold{
    .fillFirst = 2, .fillCount = 3, .rimIndex = 5, .rimWidth = 1.0, .gloss = 1.8};
inline constexpr psx::present::OutlineLettering kGaugeCyan{
    .fillFirst = 6, .fillCount = 2, .rimIndex = 8, .rimWidth = 1.0, .gloss = 1.8};
inline constexpr psx::present::OutlineLettering kGaugePink{
    .fillFirst = 9, .fillCount = 3, .rimIndex = 12, .rimWidth = 1.0, .gloss = 1.8};
inline constexpr std::array<OutlineGlyph, 17> kGaugeGlyphs{{
    {.u = 2, .v = 1, .width = 12, .height = 14, .text = U"0", .lettering = &kGaugeRed},
    {.u = 21, .v = 0, .width = 5, .height = 15, .text = U"1"},
    {.u = 34, .v = 0, .width = 11, .height = 14, .text = U"2", .lettering = &kGaugeCyan},
    {.u = 49, .v = 0, .width = 12, .height = 15, .text = U"3", .lettering = &kGaugePink},
    {.u = 65, .v = 0, .width = 14, .height = 15, .text = U"4"},
    {.u = 83, .v = 0, .width = 10, .height = 15, .text = U"5", .lettering = &kGaugeCyan},
    {.u = 98, .v = 0, .width = 11, .height = 15, .text = U"6"},
    {.u = 115, .v = 1, .width = 12, .height = 14, .text = U"7", .lettering = &kGaugeCyan},
    {.u = 130, .v = 0, .width = 11, .height = 15, .text = U"8", .lettering = &kGaugePink},
    {.u = 146, .v = 0, .width = 11, .height = 15, .text = U"9"},
    {.u = 161, .v = 0, .width = 14, .height = 14, .text = U"10", .lettering = &kGaugeCyan},
    {.u = 177, .v = 0, .width = 13, .height = 14, .text = U"11"},
    {.u = 193, .v = 0, .width = 14, .height = 14, .text = U"12", .lettering = &kGaugeCyan},
    {.u = 209, .v = 0, .width = 14, .height = 14, .text = U"13", .lettering = &kGaugePink},
    {.u = 225, .v = 0, .width = 14, .height = 14, .text = U"14"},
    {.u = 241, .v = 1, .width = 13, .height = 13, .text = U"15", .lettering = &kGaugeCyan},
    {.u = 216, .v = 16, .width = 15, .height = 14, .text = U"16"},
}};

inline constexpr std::array<OutlineGlyph, 1> kGameOverGlyphs{{
    {.u = 2, .v = 176, .width = 99, .height = 15, .text = U"Game Over!"},
}};

// By Font.
inline constexpr std::array<psx::present::OutlineFont, 8> kFonts{
    font(kTextGlyphs),
    font(kSmallGlyphs),
    font(kIconGlyphs, kArrowLettering),
    wordFont({.x = 832, .y = 256, .depth = psx::gpu::TexDepth::Indexed4}, kLabelGlyphs),
    {.page = kSpritePage, .glyphs = kGaugeGlyphs, .textFace = "Fredoka.ttf", .weight = 500, .lettering = kGaugeGold},
    wordFont(kPage, kPanelGlyphs),
    {.page = kPage, .glyphs = kPopupGlyphs, .textFace = "PopupHand.ttf", .lettering = kPopupGold},
    wordFont(kSpritePage, kGameOverGlyphs)};

// The font whose glyph a sprite piece of `width` x `height` texels from (u, v) of `page` samples, of those drawn
// through the sprite emitters (UiSprite) and not named by the drawer.
constexpr std::optional<Font> spriteFont(const psx::gpu::TexPage &page, int u, int v, int width, int height) {
  for (const Font candidate : {kIcons, kPanels, kPopups, kGameOver}) {
    const psx::present::OutlineFont &named = kFonts.at(candidate);
    if (page.x != named.page.x || page.y != named.page.y || page.depth != named.page.depth) {
      continue;
    }
    for (const OutlineGlyph &glyph : named.glyphs) {
      if (u < glyph.u + glyph.width && glyph.u < u + width && v < glyph.v + glyph.height && glyph.v < v + height) {
        return candidate;
      }
    }
  }
  return std::nullopt;
}

} // namespace tomba::text_fonts

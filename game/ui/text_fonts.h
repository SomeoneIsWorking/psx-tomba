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
#pragma once

#include "host_input.h"
#include "outline_text.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace tomba::text_fonts {

using psx::present::OutlineFace;
using psx::present::OutlineGlyph;
using psx::present::OutlineGrid;

enum Font : std::uint8_t {
  kText,   // 8x16
  kSmall,  // 8x8
  kIcons,  // 16x16
  kLabels, // the title menu's labels
  // The vitality gauge's digits, one font per colour family.
  kDigitsRed,
  kDigitsGold,
  kDigitsCyan,
  kDigitsPink,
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

constexpr std::array<OutlineGlyph, kButtons.size()> iconGlyphs() {
  std::array<OutlineGlyph, kButtons.size()> glyphs{};
  for (std::size_t b = 0; b < kButtons.size(); b++) {
    glyphs[b] = kIconGrid.button(kIconButtons + static_cast<int>(b), kButtons[b], true);
  }
  return glyphs;
}

inline constexpr auto kTextGlyphs = letterGlyphs<0>(kTextGrid);
inline constexpr auto kSmallGlyphs = letterGlyphs<kHollowSymbols.size()>(kSmallGrid);
inline constexpr auto kIconGlyphs = iconGlyphs();

// Whether a sprite at (u, v) of `page` samples one of the icon font's glyphs (UiSprite::compose's prompts).
constexpr bool iconGlyphAt(const psx::gpu::TexPage &page, int u, int v) {
  if (page.x != kPage.x || page.y != kPage.y || page.depth != kPage.depth) {
    return false;
  }
  for (const OutlineGlyph &glyph : kIconGlyphs) {
    if (u >= glyph.u && u < glyph.u + glyph.width && v >= glyph.v && v < glyph.v + glyph.height) {
      return true;
    }
  }
  return false;
}

// The CLUT index of the icon font's mid grey, which reads on both the parchment and the dark panels.
inline constexpr int kButtonInk = 4;
inline constexpr std::array<int, 1> kShadowIndices{6};
inline constexpr std::array<int, 3> kEdgeIndices{3, 4, 5};

constexpr psx::present::OutlineFont font(std::span<const OutlineGlyph> glyphs) {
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
          .buttonInk = kButtonInk};
}

// Continue, New Game, Load Game and Options: sprite definitions 0x90, 0x8E, 0x8F and 0x91.
inline constexpr std::array<OutlineGlyph, 4> kLabelGlyphs{{
    {.u = 0, .v = 17, .width = 96, .height = 16, .text = U"Continue"},
    {.u = 0, .v = 1, .width = 80, .height = 16, .text = U"NewGame"},
    {.u = 80, .v = 1, .width = 88, .height = 16, .text = U"LoadGame"},
    {.u = 168, .v = 1, .width = 72, .height = 16, .text = U"Options"},
}};

// The Arabic translation's labels (Start Game's piece lettered "Continue" as the port does), each lettered right to
// left in visual order from Arabic presentation forms, in Baloo Bhaijaan 2 ExtraBold with those forms mapped
// (BalooArabicForms.ttf).
inline constexpr std::array<OutlineGlyph, 4> kArabicLabelGlyphs{{
    {.u = 25,
     .v = 16,
     .width = 45,
     .height = 15,
     .text = U"\U0000FE94\U0000FECC\U0000FE91\U0000FE8E\U0000FE98\U0000FEE3"}, // متابعة
    {.u = 14,
     .v = 0,
     .width = 52,
     .height = 15,
     .text =
         U"\U0000FE93\U0000FEAA\U0000FEF3\U0000FEAA\U0000FE9F \U0000FE94\U0000FE92\U0000FECC\U0000FEDF"}, // لعبة جديدة
    {.u = 96,
     .v = 0,
     .width = 56,
     .height = 15,
     .text =
         U"\U0000FE94\U0000FE92\U0000FECC\U0000FEDF \U0000FEDE\U0000FEF4\U0000FEE4\U0000FEA4\U0000FE97"}, // تحميل لعبة
    {.u = 188,
     .v = 0,
     .width = 32,
     .height = 15,
     .text = U"\U0000FE95\U0000FE8D\U0000FEAD\U0000FE8E\U0000FEF4\U0000FEA7"}, // خيارات
}};

// The vitality gauge's digits (tomba2-decomp `docs/notes/vitality-gauge.md`): 16x16 cells on the 4bpp page at (384, 0),
// digit n at u 16n, each lettered in Fredoka Medium over its ink in its family's fill run inside a dark rim.
inline constexpr psx::gpu::TexPage kDigitPage{.x = 384, .y = 0, .depth = psx::gpu::TexDepth::Indexed4};
inline constexpr std::array<OutlineGlyph, 1> kDigitRedGlyphs{{
    {.u = 2, .v = 1, .width = 12, .height = 14, .text = U"0"},
}};
inline constexpr std::array<OutlineGlyph, 4> kDigitGoldGlyphs{{
    {.u = 21, .v = 0, .width = 5, .height = 15, .text = U"1"},
    {.u = 65, .v = 0, .width = 14, .height = 15, .text = U"4"},
    {.u = 98, .v = 0, .width = 11, .height = 15, .text = U"6"},
    {.u = 146, .v = 0, .width = 11, .height = 15, .text = U"9"},
}};
inline constexpr std::array<OutlineGlyph, 3> kDigitCyanGlyphs{{
    {.u = 34, .v = 0, .width = 11, .height = 14, .text = U"2"},
    {.u = 83, .v = 0, .width = 10, .height = 15, .text = U"5"},
    {.u = 115, .v = 1, .width = 12, .height = 14, .text = U"7"},
}};
inline constexpr std::array<OutlineGlyph, 2> kDigitPinkGlyphs{{
    {.u = 49, .v = 0, .width = 12, .height = 15, .text = U"3"},
    {.u = 130, .v = 0, .width = 11, .height = 15, .text = U"8"},
}};

constexpr psx::present::OutlineFont
digitFont(std::span<const OutlineGlyph> glyphs, int fillFirst, int fillCount, int rim) {
  return {
      .page = kDigitPage,
      .glyphs = glyphs,
      .textFace = "Fredoka.ttf",
      .weight = 500,
      .lettering = {.fillFirst = fillFirst, .fillCount = fillCount, .rimIndex = rim, .rimWidth = 1.0, .gloss = 1.8}};
}

// The font of the gauge's digit `digit`.
constexpr Font digitFamily(int digit) {
  constexpr std::array<Font, 10> kFamily{kDigitsRed,
                                         kDigitsGold,
                                         kDigitsCyan,
                                         kDigitsPink,
                                         kDigitsGold,
                                         kDigitsCyan,
                                         kDigitsGold,
                                         kDigitsCyan,
                                         kDigitsPink,
                                         kDigitsGold};
  return kFamily.at(static_cast<std::size_t>(digit));
}

// By Font.
constexpr psx::present::OutlineFont labelFont(std::span<const OutlineGlyph> glyphs, const char *face) {
  return {
      .page = {.x = 832, .y = 256, .depth = psx::gpu::TexDepth::Indexed4},
      .glyphs = glyphs,
      .textFace = face,
      .shadowX = 1,
      .shadowY = 1,
      .lettering = {.fillFirst = 0xA, .fillCount = 5, .rimIndex = 0xF, .rimWidth = 1.0, .lean = 0.08, .gloss = 1.8}};
}
inline constexpr std::array<psx::present::OutlineFont, 8> kFonts{font(kTextGlyphs),
                                                                 font(kSmallGlyphs),
                                                                 font(kIconGlyphs),
                                                                 labelFont(kLabelGlyphs, "Sniglet-ExtraBold.ttf"),
                                                                 digitFont(kDigitRedGlyphs, 13, 2, 12),
                                                                 digitFont(kDigitGoldGlyphs, 2, 3, 5),
                                                                 digitFont(kDigitCyanGlyphs, 6, 2, 8),
                                                                 digitFont(kDigitPinkGlyphs, 9, 3, 12)};

// With the Arabic translation (ui/arabic_patch.h) the letter fonts' rows are a proportional atlas of Arabic letters
// drawn by the patched guest, so the text and small fonts outline nothing (an outline would paint Latin letters over
// the Arabic ones); the title labels are lettered in Arabic. Smooth letters for it are a visual pack
// (tools/arabic_font_pack.py, docs/arabic.md).
inline constexpr std::span<const OutlineGlyph> kNoGlyphs{};
inline constexpr std::array<psx::present::OutlineFont, 8> kArabicFonts{
    font(kNoGlyphs),
    font(kNoGlyphs),
    font(kIconGlyphs),
    labelFont(kArabicLabelGlyphs, "BalooArabicForms.ttf"),
    digitFont(kDigitRedGlyphs, 13, 2, 12),
    digitFont(kDigitGoldGlyphs, 2, 3, 5),
    digitFont(kDigitCyanGlyphs, 6, 2, 8),
    digitFont(kDigitPinkGlyphs, 9, 3, 12)};

} // namespace tomba::text_fonts

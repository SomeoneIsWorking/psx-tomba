# Tomba! 2 in Arabic

abodora ([@abodora2](https://x.com/abodora2) on X) translated Tomba! 2 into Arabic as a patch of the US disc
(SCUS-94454). It rewrites `MAIN.EXE` in place (same
size and header) and the overlays SOP, DEMO, CRD, A03, A05 and A08. The port runs that disc as well as retail: bring
it as the Tomba! 2 disc (BIN/CUE or CHD) and it boots in Arabic. Nothing changes for any other disc.

## How the port tells

`tomba::Runtime::registerOverrides` authenticates `MAIN.EXE` before it declares a native
(`entry/main_handoff.cpp`). Retail's SHA-256 comes first; failing that the translation's
(`1b42c344…b461c8`, `entry/identity.cpp`). `ui/arabic_patch.h` records which one booted.

## What the translation changes, and what the port does with it

- **Text.** The glyph emitter (0x80078CA8) draws a proportional atlas of Arabic presentation forms (table at
  0x80014158: u, v, advance, width per index; string byte b is index b-0x20) right to left when the string lies in
  MAIN's string area or starts with byte 0x05. `Str_length` (0x80079528) returns pixel widths, and the menus centre
  on them. With the translation the port does not declare the natives that port retail's text code (DialogGlyphs,
  Font's glyph emitters and drawText/drawTextSmall, Str::length, the SOP narration scroller); the patched guest
  draws. The port's own callers of drawText/drawTextSmall call the patched guest entries.
- **HUD messages.** The segment layout lays a message out 16 to the left, not 8 (`HudGaugeEmitter::emitItem`).
- **Menus.** The port's own rows (Extras and its options) have Arabic strings in the patch's encoding
  (`ui/arabic_menu_strings.inc`, each starting with 0x05) and are centred by their measured width.
- **Title labels.** The translation redrew the labels in Arabic; the port letters them in Arabic with
  `BalooArabicForms.ttf` (Baloo Bhaijaan 2 ExtraBold, OFL) and centres the column (`text_fonts::kArabicFonts`).
- **Smooth letters.** The text and small outline fonts are empty with the translation (they would paint Latin over
  the Arabic atlas), so the Arabic text draws with the disc's own pixel font. `tools/arabic_font_pack.py` draws a
  visual pack that redraws the atlas and the drawn words at 8x from a font only, keyed to the translation's font
  upload piece by piece. Using it needs two visual-pack features psxport does not have yet: an entry's `x`/`y`
  (several pieces of one upload, the rest left to the upload) and packs that ship with the package and load
  whatever the setting.

## Optional: the title picture

A 4x upscale of the translation's title picture is not shipped (the picture is the game's art). With psxport's
`x`/`y`/`clut` keys a user pack could key one to its upload and palette: `{"upload": "4B454B2A42C38BF3", "bits": 8, "scale": 4, "indexed": false,
"x": 0, "y": 0, "clut": "4C454221FD0B890A", "file": "title.png"}` with Visual Packs on.

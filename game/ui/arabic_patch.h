// game/ui/arabic_patch.h — whether the disc is the fan Arabic translation of Tomba! 2 (docs/arabic.md).
//
// The translation patches MAIN.EXE in place: its glyph emitter draws a proportional atlas of Arabic presentation
// forms right to left, Str_length returns pixel widths, and the HUD and menus centre text by those widths. With that
// disc the port leaves the text code to the patched guest instead of its natives, which draw retail's fixed cells.
// The runtime decides once, when it authenticates MAIN.EXE (entry/main_handoff.cpp), before any native is declared.
#pragma once

class Core;

namespace tomba::arabic_patch {

// True when MAIN.EXE is the Arabic translation's; false for retail.
bool active();
void set(bool arabic);
// The port's wording changes to the translation's loaded MAIN.EXE: a finished event's label reads مكتمل, not منجز.
void adjustText(Core &core);

} // namespace tomba::arabic_patch

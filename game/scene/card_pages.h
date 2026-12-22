// game/scene/card_pages.h — CRD's save and load pages without the memory card (plan 0168): the port's card is taken,
// checks show nothing, questions with one answer are answered, and the words are about saves.
#pragma once

#include <cstdint>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::scene {

class CardPages {
public:
  // CardBrowser_init's mode bit for the title's load page, which has no game to lose; CRD tests bits 0 and 7 only.
  static constexpr std::uint32_t kFromTitle = 0x40u;

  // CRD 0x8018DD38(browser), "Select slot": takes the first port with a card and reads it.
  static void slotPage(Core *core);
  // CRD 0x8018E2B4(browser), "OK to format?": formats.
  static void formatPage(Core *core);
  // CRD 0x8018D74C(browser), the list a page opens with: the saves newest first; to save, one free block leads them
  // and the autosave, which is not the player's to write, is left out.
  static void buildList(Core *core);
  // CRD 0x8018E6BC / 0x8018ED94(browser), the save and load lists: back leaves the browser, there being no slot page.
  static void saveList(Core *core);
  static void loadList(Core *core);
  // CRD 0x8018E95C(browser), "OK to save?" / "Overwrite file?": only a save that would be replaced is asked about.
  static void saveConfirm(Core *core);
  // CRD 0x8018EFDC(browser), "OK to load this file?": asked in the game only.
  static void loadConfirm(Core *core);
  // CRD 0x8018F414(browser), a message that a button ends: it ends the browser too.
  static void message(Core *core);
  // CRD 0x8018F854(browser), the draw: no text while the card is checked, saves named instead of the card, and
  // when the selected save was made under the list's question.
  static void draw(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::scene

// game/audio/song_switch.h — class SongSwitch, the sequenced-song switcher FUN_80074BF8 and its stop FUN_80074E48.
#pragma once

#include <cstdint>
#include <optional>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

class SongSwitch {
public:
  Core *core = nullptr;

  // FUN_80074BF8(song): play song (low 7 bits; bit 7 marks a resumption, looped). Port differences: the pause menu's
  // stings play over a dialog tone, which stays the current song. Another jingle over a tone parks it in kResumeSong,
  // and AreaSlots::updateTail requests it back once the jingle ends; the parked tone is paused and replayed where it
  // stopped, where retail stops it and plays it from the start.
  void play(std::uint32_t song);
  // FUN_80074E48: stop the current song, and a sting over it, and release their slots.
  void stop();
  // Once per audio tick: gives back the voices of a sting that has ended over the current song.
  void tick();

  void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  // The current song holds more slots than its own while a sting plays over it.
  [[nodiscard]] bool stingOver() const;
  void playOver(std::uint32_t sting);
  void endSting();
  // Stop the current song, or with keepPaused hold it paused where it is.
  void release(bool keepPaused);

  std::optional<std::uint16_t> paused_; // the parked tone held paused under a jingle
};

} // namespace tomba

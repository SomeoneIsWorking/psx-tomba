#pragma once

#include <cstdint>

class Core;

namespace tomba {

// Tomba! 2's way from boot to the field without a button (PSXPORT_AUTO_SKIP): each screen is left through the owner its
// button calls. The opening movie plays to its end; PSXPORT_NO_FMV leaves it out.
class AutoDrive final {
public:
  void beforeFrame(Core &core, uint32_t frame);

private:
  enum class Screen : std::uint8_t {
    Boot,            // START stage
    FrontEnd,        // DEMO: the opening movie, then the title menu, whose New Game is taken
    ScriptedOpening, // GAME with the narration, then the scripted opening
    FreeRoam,        // GAME in ordinary play
  };

  static Screen screenOf(Core &core);

  bool armed_ = false;
  bool done_ = false;
  Screen last_ = Screen::Boot;
};

} // namespace tomba

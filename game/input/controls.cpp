#include "input/controls.h"

#include "host_input.h"
#include "items/inventory.h"

#include <SDL3/SDL_scancode.h>

#include <array>
#include <cstddef>

namespace tomba {
namespace {

using namespace psx::input;

constexpr const char *kNextWeapon = "t2_next_weapon";

// The game's button layout is always its first one (GameOptions): Cross jumps, Circle talks and uses the weapon, Square
// dashes, Triangle opens the Items pages. A prompt shows the first action of its button, so the keys that read well in
// a line of text come first. The ids carry the title because one settings file holds both games' keys.
constexpr std::array kLayout{
    KeyBinding{"t2_jump", "Jump", kButtonCross, {SDL_SCANCODE_SPACE, SDL_SCANCODE_K}, {kPadSouth}},
    KeyBinding{"t2_talk", "Talk, Read, Use", kButtonCircle, {SDL_SCANCODE_E, SDL_SCANCODE_F}, {kPadEast}},
    KeyBinding{"t2_weapon", "Use Weapon", kButtonCircle, {kMouseLeft, SDL_SCANCODE_L}, {kPadRightTrigger}},
    KeyBinding{"t2_dash",
               "Dash, Speed Up Scenes",
               kButtonSquare,
               {SDL_SCANCODE_LSHIFT, kMouseRight, SDL_SCANCODE_J},
               {kPadWest, kPadLeftTrigger}},
    KeyBinding{kNextWeapon, "Next Weapon", kButtonR1, {kWheelDown, SDL_SCANCODE_R}, {kPadRightShoulder}},
    KeyBinding{"t2_previous_weapon", "Previous Weapon", kButtonL1, {kWheelUp, SDL_SCANCODE_Q}, {kPadLeftShoulder}},
    KeyBinding{"t2_items", "Items and Events", kButtonTriangle, {SDL_SCANCODE_TAB, SDL_SCANCODE_I}, {kPadNorth}},
    KeyBinding{
        kSuitChoicesAction, "Suit Choices (Items)", kButtonSelect, {SDL_SCANCODE_C, SDL_SCANCODE_RSHIFT}, {kPadBack}},
    KeyBinding{"t2_confirm", "Confirm", kButtonCross, {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER}, {}},
    KeyBinding{"t2_back", "Back", kButtonCircle, {SDL_SCANCODE_BACKSPACE}, {}},
    KeyBinding{"t2_pause", "Pause", kButtonStart, {SDL_SCANCODE_P}, {kPadStart}},
};

// Jump under the right thumb, the weapon beside it, which also talks and reads as in the original, and Dash above,
// which stays on after a tap so that the thumb is free to jump. The next weapon shows once he carries two. Talk by
// itself is there for a player who adds it.
constexpr std::array kTouch{
    TouchButton{"t2_jump", "jump", kButtonCross, TouchCorner::BottomRight, 1.1F, 1.2F, 1.5F},
    TouchButton{"t2_weapon", "sword", kButtonCircle, TouchCorner::BottomRight, 2.65F, 1.0F, 1.25F},
    TouchButton{"t2_dash", "turbo", kButtonSquare, TouchCorner::BottomRight, 1.0F, 2.8F, 1.15F, false, true},
    TouchButton{kNextWeapon, "swap", kButtonR1, TouchCorner::BottomRight, 2.3F, 2.3F, 0.9F},
    TouchButton{"t2_pause", "pause", kButtonStart, TouchCorner::TopRight, 0.4F, 0.4F, 0.8F},
    TouchButton{"t2_items", "bag", kButtonTriangle, TouchCorner::TopRight, 1.6F, 0.4F, 0.8F},
    TouchButton{"t2_talk", "use", kButtonCircle, TouchCorner::BottomRight, 3.95F, 0.7F, 1.0F, false, false, true},
};

} // namespace

psx::input::KeyLayout keyLayout() {
  return kLayout;
}

psx::input::TouchLayout touchLayout() {
  return {.buttons = kTouch};
}

std::uint32_t touchButtonsShown(const Inventory &inventory) {
  std::uint32_t shown = ~0u;
  for (std::size_t place = 0; place < kTouch.size(); ++place) {
    if (kTouch.at(place).id == kNextWeapon && inventory.weaponsCarried() < 2) {
      shown &= ~(1u << place);
    }
  }
  return shown;
}

} // namespace tomba

#include "controls.h"

#include <SDL3/SDL_scancode.h>

#include <array>

namespace tomba1 {
namespace {

using namespace psx::input;

// The game's button layout is always its first one (its options page, which turned it, is no longer opened). A prompt
// shows the first action of its button that has a key. The ids carry the title because one settings file holds both
// games' keys.
constexpr std::array kLayout{
    KeyBinding{"t1_confirm", "Confirm", kButtonCross, {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER}, {}},
    KeyBinding{"t1_back", "Back", kButtonCircle, {SDL_SCANCODE_BACKSPACE}, {}},
    KeyBinding{"t1_jump", "Jump", kButtonCross, {SDL_SCANCODE_SPACE, SDL_SCANCODE_K}, {kPadSouth}},
    KeyBinding{"t1_weapon",
               "Use Weapon",
               kButtonCircle,
               {kMouseLeft, SDL_SCANCODE_F, SDL_SCANCODE_L},
               {kPadEast, kPadRightTrigger}},
    KeyBinding{"t1_talk", "Talk, Read, Swim Stroke", kTalk, {SDL_SCANCODE_E, SDL_SCANCODE_J}, {kPadWest}},
    KeyBinding{"t1_dash", "Dash", kButtonSquare, {SDL_SCANCODE_LSHIFT, kMouseRight}, {kPadLeftTrigger}},
    KeyBinding{"t1_look",
               "Look (Hold, with Up or Down)",
               kButtonL1,
               {SDL_SCANCODE_LCTRL, SDL_SCANCODE_Q},
               {kPadLeftShoulder, kPadRightShoulder}},
    KeyBinding{"t1_items", "Items", kButtonTriangle, {SDL_SCANCODE_TAB, SDL_SCANCODE_I}, {kPadNorth}},
    KeyBinding{"t1_pages", "Map, Events, Status", kButtonSelect, {SDL_SCANCODE_M}, {kPadBack}},
    KeyBinding{"t1_pause", "Pause", kButtonStart, {SDL_SCANCODE_P}, {kPadStart}},
};

// Jump under the right thumb, the weapon beside it and Dash above, which stays on after a tap so that the thumb is free
// to jump. Talk is Dash's button in the original, but a talk or a swimming stroke is a tap that ends, so it has its
// own.
constexpr std::array kTouch{
    TouchButton{"t1_jump", "jump", kButtonCross, TouchCorner::BottomRight, 1.1F, 1.2F, 1.5F},
    TouchButton{"t1_weapon", "sword", kButtonCircle, TouchCorner::BottomRight, 2.65F, 1.0F, 1.25F},
    TouchButton{"t1_dash", "dash", kButtonSquare, TouchCorner::BottomRight, 1.0F, 2.8F, 1.15F, false, true},
    TouchButton{"t1_talk", "use", kTalk, TouchCorner::BottomRight, 2.3F, 2.3F},
    TouchButton{"t1_pause", "pause", kButtonStart, TouchCorner::TopRight, 0.4F, 0.4F, 0.8F},
    // Select's list: Item, Event, Status, Map. Below the pause, since the AP number ends beside it.
    TouchButton{"t1_pages", "bag", kButtonSelect, TouchCorner::TopRight, 0.4F, 1.6F, 0.8F},
    TouchButton{"t1_look", "view", kButtonL1, TouchCorner::BottomRight, 3.95F, 0.7F, 0.9F, false, false, true},
    TouchButton{"t1_items", "bag", kButtonTriangle, TouchCorner::TopRight, 1.6F, 1.6F, 0.8F, false, false, true},
};

} // namespace

psx::input::KeyLayout keyLayout() {
  return kLayout;
}

psx::input::TouchLayout touchLayout() {
  return {.buttons = kTouch};
}

} // namespace tomba1

#include "ui/items_tab.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "guest_call.h"
#include "input/controls.h"
#include "input/pad_edges.h"
#include "native_dispatch.h"
#include "ui/subscreen_hint.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace tomba {
namespace {

constexpr std::uint32_t kTabStep = 0x80036DFCu; // (state): the Items tab's step, entered from FUN_800346BC

constexpr std::uint32_t kSound = 0x80074590u; // (id, 0, 0)
constexpr std::uint32_t kConfirmSound = 0x11u;
constexpr std::uint32_t kRefuseSound = 0x12u;
constexpr std::uint32_t kCancelSound = 0x14u;
constexpr std::uint32_t kCursorSound = 0x15u;

constexpr std::uint8_t kEquipmentKind = 0u;

// The hint font's CLUT rows: white for an effect that is on, dark brown for one that is off, yellow for the chooser's
// mark; the words around them keep the hint's own grey.
constexpr std::uint32_t kOnColour = 0x16u;
constexpr std::uint32_t kOffColour = 0x13u;
constexpr std::uint32_t kMarkColour = 0x11u;
constexpr std::string_view kLends = "Lends:";
constexpr std::string_view kMark = ">";
constexpr std::string_view kOpen = ":change"; // after the name of the key or button that opens the choices
// Bytes 0x01 and 0x02 draw the cross and circle buttons.
constexpr std::string_view kChoose = "\x01:on/off \x02:done";

constexpr std::size_t kMaxParts = 8;

struct Effects {
  std::array<const SuitPower *, kMaxParts> parts{};
  std::size_t count = 0;
};

// The powers an item lends.
Effects effectsOf(int item) {
  Effects effects;
  if (item < 0) {
    return effects;
  }
  for (const SuitPower &power : ModSettings::suitPowers()) {
    if (power.lentBy(static_cast<std::uint8_t>(item)) && effects.count < effects.parts.size()) {
      effects.parts[effects.count++] = &power;
    }
  }
  return effects;
}

// The key or controller button that opens the choices, as the device in use names it; none by touch, which has no
// button for them.
std::string openPrompt(Core &core) {
  const psx::input::HostInput &input = core.game->hostInput;
  const psx::input::KeyBinding *action = core.game->hostInput.keys().action(kSuitChoicesAction);
  if (action == nullptr || input.glyphs().family() == psx::input::PadFamily::Touch) {
    return {};
  }
  const bool keyboard = input.glyphs().family() == psx::input::PadFamily::Keyboard;
  std::string name = keyboard ? psx::input::KeyMap::describe(*action) : input.glyphs().padName(action->pad.front());
  name.resize(std::min(name.find(','), name.size()));
  return name.empty() ? name : name + std::string(kOpen);
}

// FUN_80036BAC, the Items list's sort: each held item's place by name among the held ones of its kind (one that can be
// used, or not). The guest compares every pair, past a frame's cycles with some fifty items.
constexpr std::uint32_t kSort = 0x80036BACu;
constexpr std::uint32_t kItemTable = 0x800A2BE8u; // {u8 kind; +4 name}, 12 bytes each
constexpr std::uint32_t kItemBytes = 12u;
constexpr std::uint32_t kHeld = 0x800BFAB4u;   // u8 by item
constexpr std::uint32_t kPlaces = 0x800BFBB4u; // u8 by item
constexpr std::uint32_t kItems = 0x100u;

void sortByName(Core *core) {
  struct Held {
    std::uint32_t item;
    bool used;
    std::string name;
  };
  std::vector<Held> held;
  for (std::uint32_t item = 0; item < kItems; ++item) {
    if (core->mem_r8(kHeld + item) == 0u) {
      continue;
    }
    const std::uint32_t entry = kItemTable + (item * kItemBytes);
    Held &added = held.emplace_back(Held{.item = item, .used = core->mem_r8(entry) != 0u, .name = {}});
    for (std::uint32_t at = core->mem_r32(entry + 4u); at != 0u && core->mem_r8(at) != 0u; ++at) {
      const char letter = static_cast<char>(core->mem_r8(at));
      added.name.push_back(letter == '\n' ? ' ' : letter);
    }
  }
  for (const Held &one : held) {
    const auto before = std::ranges::count_if(held, [&one](const Held &other) {
      return other.used == one.used && other.name < one.name;
    });
    core->mem_w8(kPlaces + one.item, static_cast<std::uint8_t>(before));
  }
}

void playSound(Core &core, std::uint32_t id) {
  psx::cpu::callGuestNow(core, __func__, kSound, id, 0u, 0u);
}

int width(std::string_view text) {
  return static_cast<int>(text.size()) * HintWriter::kGlyph;
}

} // namespace

int ItemsTab::selectedItem(Core &core) {
  using namespace subscreen;
  if (core.mem_r8(kState + kPhase) != kRunning || core.mem_r8(kState + kTab) != 0u ||
      core.mem_r8(kState + kEntered) == 0u || core.mem_r8(kState + kStep) != kBrowsing) {
    return -1;
  }
  const std::uint32_t item = psx::cpu::callGuestNowResult(
      core, __func__, kItemAt, kState, core.mem_r8(kState + kRow), core.mem_r8(kState + kColumn));
  return item == kNoItem ? -1 : static_cast<int>(item);
}

bool ItemsTab::hint(Core &core, const HintWriter &writer) const {
  if (core.mem_r8(subscreen::kState + subscreen::kHintKind) != kEquipmentKind) {
    return false;
  }
  const Effects effects = effectsOf(selectedItem(core));
  if (effects.count == 0) {
    return false;
  }
  // Words flow one glyph apart and wrap at the box's right edge, indented one glyph: the chooser's mark sits in the
  // space before its effect.
  HintWriter::Place at{.x = HintWriter::kLeft, .y = HintWriter::kTop};
  const auto place = [&at](std::string_view text) {
    if (at.x != HintWriter::kLeft && at.x + width(text) > HintWriter::kRight) {
      at = {.x = HintWriter::kLeft + HintWriter::kGlyph, .y = at.y + HintWriter::kLineHeight};
    }
    const HintWriter::Place placed = at;
    at.x += width(text) + HintWriter::kGlyph;
    return placed;
  };
  const std::string_view lends = core.game->playerMods.text(kLends);
  writer.text(place(lends), HintWriter::kColour, lends);
  for (std::size_t i = 0; i < effects.count; ++i) {
    const SuitPower &part = *effects.parts[i];
    const std::string_view label = core.game->playerMods.text(part.label);
    const HintWriter::Place placed = place(label);
    writer.text(placed, part.on() ? kOnColour : kOffColour, label);
    if (editing_ && i == part_) {
      writer.text({.x = placed.x - HintWriter::kGlyph, .y = placed.y}, kMarkColour, kMark);
    }
  }
  const std::string prompt = editing_ ? std::string(core.game->playerMods.text(kChoose)) : openPrompt(core);
  writer.text(place(prompt), HintWriter::kColour, prompt);
  return true;
}

void ItemsTab::step(Core &core, std::uint32_t state) {
  const Effects effects = effectsOf(selectedItem(core));
  const std::uint16_t pressed = core.mem_r16(PadEdges::kPressed);
  if (!editing_) {
    if (effects.count == 0 || (pressed & PadEdges::kSelect) == 0u) {
      core.r[4] = state;
      psx::cpu::callOriginalToReturn(core, kTabStep, psx::cpu::ExecutionBudget::currentTurn(core), __func__);
      return;
    }
    editing_ = true;
    part_ = 0;
    playSound(core, kConfirmSound);
    return;
  }
  if (effects.count == 0 || (pressed & (PadEdges::kSelect | PadEdges::kCircle)) != 0u) {
    editing_ = false;
    playSound(core, kCancelSound);
    return;
  }
  if ((pressed & PadEdges::kCross) != 0u) {
    const SuitPower &part = *effects.parts[part_];
    part.toggle();
    core.game->mods.save();
    lucent::info("suit-effects", "{} {}", part.label, part.on() ? "on" : "off");
    playSound(core, kConfirmSound);
    return;
  }
  const int dir = (pressed & PadEdges::kRight) != 0u ? 1 : (pressed & PadEdges::kLeft) != 0u ? -1 : 0;
  if (dir == 0) {
    return;
  }
  const std::ptrdiff_t next = static_cast<std::ptrdiff_t>(part_) + dir;
  if (next < 0 || next >= static_cast<std::ptrdiff_t>(effects.count)) {
    playSound(core, kRefuseSound);
    return;
  }
  part_ = static_cast<std::size_t>(next);
  playSound(core, kCursorSound);
}

void ItemsTab::ovStep(Core *c) {
  Session &session = sessionOf(c);
  // A replayed page step must not take the frame's presses a second time.
  if (session.drawReplay.frame().replaying()) {
    if (!session.itemsTab.editing_) {
      psx::cpu::callOriginalToReturn(*c, kTabStep, psx::cpu::ExecutionBudget::currentTurn(*c), __func__);
    }
    return;
  }
  session.itemsTab.step(*c, c->r[4]);
}

void ItemsTab::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kTabStep, "ItemsTab::step", ovStep);
  natives.declare(kSort, "ItemsTab::sortByName", sortByName);
}

} // namespace tomba

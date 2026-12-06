#pragma once

#include "core.h"

#include <array>
#include <cstdint>
#include <string>

namespace tomba {

// A guest name as a host label: the game's two-line names break with '\n', a label reads them as one line.
inline std::string labelText(Core &core, std::uint32_t address) {
  std::array<char, 64> text{};
  core.readCString(address, text.data(), text.size());
  std::string label(text.data());
  for (char &c : label) {
    if (c == '\n') {
      c = ' ';
    }
  }
  return label;
}

} // namespace tomba

#pragma once

#include "core.h"
#include "ui/label_text.h"

#include <cstdint>
#include <string>

namespace tomba {

// g_ItemText (0x800A2BE8): 12 bytes per item id {u8 kind, u8, u16, name, note}. The table ends where tbl_strp
// (0x800A33C8) begins, so ids 0..0xA7 are items.
class ItemText {
public:
  static constexpr std::uint32_t kTable = 0x800A2BE8u;
  static constexpr std::uint32_t kStride = 12u;
  static constexpr std::uint32_t kCount = (0x800A33C8u - kTable) / kStride;
  static constexpr std::uint32_t kNameAt = 4u;
  static constexpr std::uint32_t kNoteAt = 8u;

  // 0 equipment, 1 command, else other: the Items tab's lists and the inventory's quest-pass variant.
  static std::uint8_t kind(Core &core, std::uint32_t item) {
    return core.mem_r8(kTable + item * kStride);
  }
  static std::uint32_t note(Core &core, std::uint32_t item) {
    return core.mem_r32(kTable + item * kStride + kNoteAt);
  }
  static std::string name(Core &core, std::uint32_t item) {
    return labelText(core, core.mem_r32(kTable + item * kStride + kNameAt));
  }
};

} // namespace tomba

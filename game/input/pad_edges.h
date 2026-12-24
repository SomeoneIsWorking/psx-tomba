#pragma once

#include "core.h"

#include <cstdint>

namespace tomba {

// The pad edge words FUN_800788AC (Engine::padEdgeFence) writes once per logic frame.
class PadEdges {
public:
  // 0x800E7E68: u16, the buttons newly pressed this frame (cur & ~prev).
  inline static constexpr std::uint32_t kPressed = 0x800E7E68u;
  // 0x800ECF54: u16, this frame's pad sample (g_PadCurrent).
  inline static constexpr std::uint32_t kCurrent = 0x800ECF54u;
  // 0x1F800174: u16, the confirm button's bit in the button layout.
  inline static constexpr std::uint32_t kConfirmMask = 0x1F800174u;
  inline static constexpr std::uint16_t kSelect = 0x0001u;
  inline static constexpr std::uint16_t kStart = 0x0008u;
  inline static constexpr std::uint16_t kRight = 0x0020u;
  inline static constexpr std::uint16_t kLeft = 0x0080u;
  inline static constexpr std::uint16_t kL2 = 0x0100u;
  inline static constexpr std::uint16_t kR2 = 0x0200u;
  inline static constexpr std::uint16_t kL1 = 0x0400u;
  inline static constexpr std::uint16_t kR1 = 0x0800u;
  inline static constexpr std::uint16_t kCircle = 0x2000u;
  inline static constexpr std::uint16_t kCross = 0x4000u;
  inline static constexpr std::uint16_t kSquare = 0x8000u;

  // 0x1F800136: u8, 2 and up while a full page (Items, a card page) holds the field off.
  inline static constexpr std::uint32_t kPageGate = 0x1F800136u;

  // `pressed` as a full page takes it: L1 and R1, which change the weapon in the field, turn a list's page as L2 and R2
  // do, so the wheel and the bumpers scroll it. Retail's L1 and R1 sort the Items list there, which its SORT cell does.
  static std::uint16_t withListPaging(Core &core, std::uint16_t pressed) {
    if (core.mem_r8(kPageGate) < 2u) {
      return pressed;
    }
    const unsigned page = ((pressed & kL1) != 0u ? kL2 : 0u) | ((pressed & kR1) != 0u ? kR2 : 0u);
    return static_cast<std::uint16_t>((pressed & ~(kL1 | kR1)) | page);
  }
  static bool startPressed(Core &core) {
    return (core.mem_r16(kPressed) & kStart) != 0;
  }
  // The buttons that leave a scene the player does not control.
  static bool startOrCrossPressed(Core &core) {
    return (core.mem_r16(kPressed) & (kStart | kCross)) != 0;
  }
};

} // namespace tomba

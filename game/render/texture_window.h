// game/render/texture_window.h — libgpu's DR_TWIN, the texture-window packet a draw links before the records it
// scrolls.
#pragma once

#include "guest_ordering_table.h"

#include <cstdint>

namespace tomba::render {

inline constexpr std::uint32_t kTextureWindowWords = 2u;
inline constexpr std::uint32_t kTextureWindowBytes = 0xCu;

// The packet's word for a window RECT, as the inlined SetTexWindow builds it.
constexpr std::uint32_t textureWindow(std::uint32_t x, std::uint32_t y, std::int32_t w, std::int32_t h) {
  const auto negW = static_cast<std::uint32_t>(-w);
  const auto negH = static_cast<std::uint32_t>(-h);
  return 0xE2000000u | (((y & 0xFFu) >> 3) << 15) | (((x & 0xFFu) >> 3) << 10) | ((negH << 2) & 0x3E0u) |
         ((negW & 0xFFu) >> 3);
}

inline void linkTextureWindow(const psx::present::EmitMemory &memory,
                              const OrderingTable &ot,
                              std::uint32_t packet,
                              std::uint32_t window,
                              std::uint32_t bucket) {
  memory.mem_w32(packet + 4u, window);
  memory.mem_w32(packet + 8u, 0u);
  ot.link({.packet = packet, .words = kTextureWindowWords, .bucket = bucket});
}

} // namespace tomba::render

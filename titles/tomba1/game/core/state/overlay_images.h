// The area overlays the native code knows, by the content identity of their landed read.
#pragma once

#include <cstdint>

namespace tomba1 {

// Area 2 (LBA 4137, 0xD800 bytes at 0x800E7388), SHA-256 0b789d0875eeb235...
inline constexpr std::uint64_t kAreaTwoOverlay = 0x0B789D0875EEB235ull;
// Area 4 (LBA 7125, 0x4E000 bytes at 0x800E7388), SHA-256 e12a3c27e1dd9ddc...
inline constexpr std::uint64_t kAreaFourOverlay = 0xE12A3C27E1DD9DDCull;
// Areas 5 and 8, overhead (LBA 8583 and 11733, 0x21800 bytes at 0x800E7388), SHA-256 a1c1865fa556415b...
inline constexpr std::uint64_t kAreaFiveOverlay = 0xA1C1865FA556415Bull;

// OPTSUB00, the title menu and its options (7 sectors at 0x800E7388), SHA-256 969ac141427e7c8d...
inline constexpr std::uint64_t kTitleOverlay = 0x969AC141427E7C8Dull;
// DSPSUB2, the memory card pages (LBA 103092, 0xF000 bytes), SHA-256 112e149ab1d80104...
inline constexpr std::uint64_t kCardPagesOverlay = 0x112E149AB1D80104ull;

} // namespace tomba1

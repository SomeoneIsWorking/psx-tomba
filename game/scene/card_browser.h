// game/scene/card_browser.h — CRD's browser block g_CardBrowser and the save files it reads and writes
// (tomba2-decomp docs/notes/memory-card-saves.md).
#pragma once

#include <array>
#include <cstdint>
#include <cstdio>

namespace tomba::scene::card {

// `BASCUSP94454T2-NN`, NN below kFiles; kFileBytes each, the state image from kImage.
inline constexpr std::uint8_t kFiles = 15;
inline constexpr std::uint32_t kFileBytes = 0x980u;
inline constexpr std::uint32_t kImage = 0x380u;

inline std::array<char, 24> fileName(std::uint8_t number) {
  std::array<char, 24> name{};
  std::snprintf(name.data(), name.size(), "BASCUSP94454T2-%02u", static_cast<unsigned>(number));
  return name;
}

inline constexpr std::uint32_t kCardMenuStep = 0x8007BE18u; // FUN_8007BE18(mode): sm+0x50 0 runs CardBrowser_init
inline constexpr std::uint32_t kPageAnswer = 0x50u;         // sm, CardMenu_step's switch
inline constexpr std::uint32_t kBrowser = 0x800BF498u;      // g_CardBrowser
inline constexpr std::uint32_t kListCount = 0x800E7AD8u;    // the list buffer: s16 count, entries from +4
inline constexpr std::uint32_t kListNumber = 0x800E7ADCu;   // the first entry: file number, present, Tomba save
// g_CardBrowser fields.
inline constexpr std::uint32_t kCheckPort = 0x3Du;
inline constexpr std::uint32_t kResult = 0x3Eu; // 0 busy, 1 ok, else failed
inline constexpr std::uint32_t kOp = 0x3Fu;
inline constexpr std::uint32_t kCheckPhase = 0x40u;
inline constexpr std::uint32_t kLastCheck = 0x41u; // the port check's last result, 0 a card, 0xFF in flight
inline constexpr std::uint32_t kPort = 0x46u;
inline constexpr std::uint32_t kListIndex = 0x47u;
inline constexpr std::uint32_t kLastNumber = 0x48u; // + port
inline constexpr std::uint32_t kOpDelay = 0x51u;
inline constexpr std::uint32_t kRetries = 0x5Au;
inline constexpr std::uint8_t kChecking = 0xFFu;

} // namespace tomba::scene::card

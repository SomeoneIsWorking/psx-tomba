#include "save_file.h"

#include "core.h"
#include "disc_file.h"
#include "game.h"
#include "guest_call.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cstdio>

namespace tomba1 {
namespace {

constexpr const char *kCardPages = "/SYSTEM/DSPSUB2.BIN;1";
constexpr std::uint32_t kCardPagesBase = 0x800E7388u;
constexpr std::uint32_t kTitleTemplate = 0x800E74F4u; // TOMBA! [00] 000:00 P=00 Level0, Shift-JIS
constexpr std::uint32_t kDigitStrings = 0x800F5424u;  // u32[10] -> the fullwidth digit's two bytes
constexpr std::uint32_t kIconClut = 0x800F55CCu;
constexpr std::uint32_t kIcon = 0x800F544Cu;
constexpr std::uint32_t kTitleBytes = 0x40u;
constexpr std::uint32_t kClutBytes = 0x20u;
constexpr std::uint32_t kIconBytes = 0x180u;

constexpr std::uint32_t kGame = 0x8009BCC8u;
constexpr std::uint32_t kGameBytes = 0x988u;
constexpr std::uint32_t kImage = 0x200u;
constexpr std::uint32_t kChecksum = SaveFile::kBytes - 1u;
constexpr std::uint32_t kInitGameConfig = 0x800177D8u;
constexpr std::uint32_t kPlayerPosition = 0x800A53A8u; // 3 x s32
constexpr std::uint32_t kButtonConfig = 0x8009E744u;   // u16, BUTTON_CONFIG_INDEX

// GAME fields.
constexpr std::uint32_t kPlayTime = 0x08u; // u32, 1/60 s
constexpr std::uint32_t kHealth = 0x10u;
constexpr std::uint32_t kMaxHealth = 0x11u;
constexpr std::uint32_t kLevel = 0x13u;
constexpr std::uint32_t kLives = 0x20u;
constexpr std::uint32_t kSpawnPoint = 0x22u;
constexpr std::uint32_t kButtonConfigCopy = 0x5BCu;
constexpr std::uint32_t kSavedPosition = 0x954u;

// Title digits: slot, play time hhh:mm (the colon's place skipped), lives, level.
constexpr std::uint32_t kSlotDigits = 0x14u;
constexpr std::uint32_t kTimeDigits = 0x1Cu;
constexpr std::uint32_t kLivesDigits = 0x2Eu;
constexpr std::uint32_t kLevelDigits = 0x3Eu;
constexpr std::uint32_t kTimeColon = 3u;

constexpr std::uint32_t kFramesPerHour = 216000u;
constexpr std::uint32_t kFramesPerMinute = 3600u;

std::uint32_t readU32(std::span<const std::uint8_t> bytes, std::uint32_t at) {
  return bytes[at] | (bytes[at + 1u] << 8) | (bytes[at + 2u] << 16) |
         (static_cast<std::uint32_t>(bytes[at + 3u]) << 24);
}

// The XOR memCardStoreChecksum / memCardVerifyChecksum take over the GAME part.
std::uint8_t checksum(std::span<const std::uint8_t> file) {
  std::uint8_t sum = 0;
  for (std::uint32_t at = kImage; at < kChecksum; ++at) {
    sum ^= file[at];
  }
  return sum;
}

} // namespace

std::string SaveFile::name(int number) {
  std::array<char, 24> text{};
  std::snprintf(text.data(), text.size(), "BASCUS-94236TOMBA-%02d", number);
  return text.data();
}

std::optional<std::vector<std::uint8_t>> SaveFile::build(Core &core, int number) {
  std::vector<std::uint8_t> pages;
  if (!psx::cd::readDiscFile(core.game->disc, kCardPages, pages) ||
      pages.size() < kIcon + kIconBytes - kCardPagesBase || pages.size() < kIconClut + kClutBytes - kCardPagesBase) {
    lucent::error("autosave", "the disc's {} does not hold the save's title and icon", kCardPages);
    return std::nullopt;
  }
  const auto from = [&](std::uint32_t address) {
    return pages.begin() + (address - kCardPagesBase);
  };
  std::vector<std::uint8_t> file(SaveFile::kBytes, 0u);
  file[0] = 'S';
  file[1] = 'C';
  file[2] = 0x13u; // the three-frame icon
  file[3] = 1u;    // one block
  std::copy_n(from(kTitleTemplate), kTitleBytes, file.begin() + 4);
  const auto digits = [&](std::uint32_t at, std::initializer_list<std::uint32_t> values) {
    for (const std::uint32_t value : values) {
      const std::uint32_t string = readU32(pages, kDigitStrings - kCardPagesBase + value * 4u);
      std::copy_n(from(string), 2, file.begin() + at);
      at += 2u;
    }
  };
  const auto n = static_cast<std::uint32_t>(number);
  digits(kSlotDigits, {(n / 10u) % 10u, n % 10u});
  const std::uint32_t frames = core.mem_r32(kGame + kPlayTime);
  const std::uint32_t hours = (frames / kFramesPerHour) % 1000u;
  const std::uint32_t minutes = frames / kFramesPerMinute - (frames / kFramesPerHour) * 60u;
  digits(kTimeDigits, {(hours / 100u) % 10u, (hours / 10u) % 10u, hours % 10u});
  digits(kTimeDigits + (kTimeColon + 1u) * 2u, {(minutes / 10u) % 10u, minutes % 10u});
  const std::uint32_t lives = core.mem_r8(kGame + kLives);
  digits(kLivesDigits, {(lives / 10u) % 10u, lives % 10u});
  const std::uint32_t level = core.mem_r8(kGame + kLevel);
  digits(kLevelDigits, {(level / 10u) % 10u, level % 10u});
  std::copy_n(from(kIconClut), kClutBytes, file.begin() + 0x60);
  std::copy_n(from(kIcon), kIconBytes, file.begin() + 0x80);

  for (std::uint32_t at = 0; at < kGameBytes; ++at) {
    file[kImage + at] = core.mem_r8(kGame + at);
  }
  const auto game = [&](std::uint32_t field) -> std::uint8_t & {
    return file[kImage + field];
  };
  for (std::uint32_t at = 0; at < 12u; ++at) {
    game(kSavedPosition + at) = core.mem_r8(kPlayerPosition + at);
  }
  game(kSpawnPoint) = 0u;
  game(kSpawnPoint + 1u) = 0u;
  game(0x12u) = 1u;
  game(0x986u) = core.mem_r8(kButtonConfig);
  game(0x984u) = core.mem_r8(0x8009C9E4u);
  game(0x985u) = core.mem_r8(0x8009E450u);
  game(0x32u) = core.mem_r8(0x8009C97Au);
  file[kChecksum] = checksum(file);
  return file;
}

bool SaveFile::load(Core &core, std::span<const std::uint8_t> file) {
  if (file.size() < kBytes || checksum(file) != file[kChecksum]) {
    return false;
  }
  psx::cpu::callGuestNow(core, "SaveFile::load", kInitGameConfig);
  for (std::uint32_t at = 0; at < kGameBytes; ++at) {
    core.mem_w8(kGame + at, file[kImage + at]);
  }
  core.mem_w8(kGame + kButtonConfigCopy, core.mem_r8(kButtonConfig));
  core.mem_w8(kGame + kHealth, core.mem_r8(kGame + kMaxHealth));
  return true;
}

std::optional<std::vector<std::uint8_t>> SaveFile::read(Core &core, int number) {
  Memcard &card = core.game->memcard;
  const int block = card.dirFind(name(number).c_str());
  std::vector<std::uint8_t> file(kBytes);
  if (block < 0 || !card.readFile(block, 0, file)) {
    return std::nullopt;
  }
  return file;
}

std::optional<int> SaveFile::newest(Core &core) {
  Memcard &card = core.game->memcard;
  return core.game->cardAutosave.newest(kFiles, name, [&card](int block) -> std::uint64_t {
    std::array<std::uint8_t, 4> time{};
    return card.readFile(block, kImage + kPlayTime, time) ? readU32(time, 0) : 0u;
  });
}

} // namespace tomba1

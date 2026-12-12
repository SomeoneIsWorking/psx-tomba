#include "ui/arabic_patch.h"

#include "core.h"

#include <array>
#include <cstdint>

namespace tomba::arabic_patch {
namespace {
bool gActive = false;
} // namespace

bool active() {
  return gActive;
}

void set(bool arabic) {
  gActive = arabic;
}

void adjustText(Core &core) {
  // "منجز" (complete) at 0x80013D94, four letters in an eight-byte slot, becomes "مكتمل" in the patch's encoding.
  constexpr std::uint32_t kComplete = 0x80013D94u;
  constexpr std::array<std::uint8_t, 5> kOld{0xC7, 0xCC, 0x63, 0x73, 0x00};
  constexpr std::array<std::uint8_t, 6> kNew{0xC7, 0xC0, 0x5B, 0xC8, 0xC2, 0x00};
  for (std::size_t i = 0; i < kOld.size(); i++) {
    if (core.mem_r8(kComplete + i) != kOld[i]) {
      return;
    }
  }
  for (std::size_t i = 0; i < kNew.size(); i++) {
    core.mem_w8(kComplete + i, kNew[i]);
  }
}

} // namespace tomba::arabic_patch

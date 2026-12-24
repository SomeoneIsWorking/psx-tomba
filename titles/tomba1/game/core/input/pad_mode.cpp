#include "pad_mode.h"

#include "controls.h"
#include "core.h"

#include <cstdint>

namespace tomba1 {
namespace {

constexpr std::size_t kAnalogBytes = 8;
constexpr std::size_t kButtonsLow = 2;
constexpr std::size_t kButtonsHigh = 3;
constexpr std::size_t kLeftX = 6;
constexpr std::size_t kLeftY = 7;
constexpr std::uint8_t kDirections = 0xF0; // active low

// The bytes playerDecodePadInput reads as a stick at rest.
constexpr std::uint8_t kRestFirst = 0x50;
constexpr std::uint8_t kRestEnd = 0xB0;

// The held buttons, and the buttons playerDecodePadInput last saw: only it writes them, so they are stale after a
// digital spell and would turn a held button into a new press.
constexpr std::uint32_t kHeld = 0x8009C9D8u;
constexpr std::uint32_t kDecodedBefore = 0x800A5474u;

// The second button byte of the pad's buffer, which the host fills and, through the controller port, the guest's own
// library too.
constexpr std::uint32_t kBufferHigh = 0x8009EB58u + 3u;

bool atRest(std::uint8_t axis) {
  return axis >= kRestFirst && axis < kRestEnd;
}

} // namespace

void PadMode::beforeRead(Core &core) {
  constexpr std::uint8_t kMark = kTalkMark >> 8U;
  constexpr std::uint8_t kSquare = psx::input::kButtonSquare >> 8U;
  const std::uint8_t sampled = core.mem_r8(kBufferHigh); // active low
  std::uint8_t high = sampled;
  const bool talk = (high & kMark) == 0;
  if (talk && !talkHeld_ && squareHeld_) {
    high |= kSquare;
  }
  talkHeld_ = talk;
  squareHeld_ = (high & kSquare) == 0;
  high |= kMark;
  core.mem_w8(kBufferHigh, high);
  sampled_ = sampled;
}

void PadMode::afterRead(Core &core) {
  core.mem_w8(kBufferHigh, sampled_);
}

psx::input::PadPacket PadMode::packetFor(Core &core, const psx::input::PadPacket &sampled) {
  const psx::input::PadPacket &packet = sampled;
  if (packet.size != kAnalogBytes) {
    return packet;
  }
  const auto &bytes = packet.bytes;
  if (!atRest(bytes[kLeftX]) || !atRest(bytes[kLeftY])) {
    if (digital_) {
      core.mem_w16(kDecodedBefore, core.mem_r16(kHeld));
    }
    digital_ = false;
  } else if ((bytes[kButtonsLow] & kDirections) != kDirections) {
    digital_ = true;
  }
  if (!digital_) {
    return packet;
  }
  return psx::input::PadPacket::digital(static_cast<std::uint16_t>(bytes[kButtonsLow] + (bytes[kButtonsHigh] * 0x100)));
}

} // namespace tomba1

// pad_mode.h — the pad as Tomba! 1 is told it reads it: a digital one while the player steers with the d-pad, and a
// press of its own for Talk while Dash is held.
#pragma once

#include "pad_delivery.h"

#include <cstdint>

class Core;

namespace tomba1 {

// The player's step on an analog pad (kind 7 at 0x8009C978) decodes the left stick with playerDecodePadInput
// 0x800288C4, which drops the d-pad's bits, so Tomba only walks with the stick there. On a digital pad (kind 4) the
// same code walks by the d-pad. The packet therefore takes the kind of what the player last steered with: digital
// from a d-pad press with the stick at rest, analog again once the stick leaves the decoder's own dead zone.
class PadMode {
public:
  // `packet` as the game should read it now.
  psx::input::PadPacket packetFor(Core &core, const psx::input::PadPacket &packet);

  // Around the game's own read of the buttons (updatePadInput). Talk and Dash are both Square: a Talk pressed
  // (kTalkMark) while Square is down lets go of it for one read, so the game sees a new press; the mark itself never
  // reaches the game. The pad's buffer is the one place both the host's packet and the guest's own library fill.
  void beforeRead(Core &core);
  void afterRead(Core &core);

private:
  bool digital_ = false;
  bool talkHeld_ = false;
  bool squareHeld_ = false;
  std::uint8_t sampled_ = 0xFFu;
};

} // namespace tomba1

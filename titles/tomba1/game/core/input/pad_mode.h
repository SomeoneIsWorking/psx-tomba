// pad_mode.h — which controller Tomba! 1 is told it reads: a digital pad while the player steers with the d-pad.
#pragma once

#include "pad_delivery.h"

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

private:
  bool digital_ = false;
};

} // namespace tomba1

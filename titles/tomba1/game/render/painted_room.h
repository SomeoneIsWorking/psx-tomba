// Tomba! 1's widescreen projection: a card page is the buffer's picture alone, and a painted room is one picture wider
// than the buffer, so its frames hold picture only as far as the picture's own edges. A model room's view stops where
// its model ends (RoomView).
#pragma once

#include "guest_widescreen_projection.h"

namespace tomba1 {

class PaintedRoomProjection final : public psx::present::GuestWidescreenProjection {
public:
  // None while a card page shows; while a painted room's picture is drawn, the picture's columns beyond the 320-column
  // buffer, which bound the view as well; otherwise unbounded.
  psx::present::PictureBeyondBuffer pictureBeyondBuffer(Core &core) const override;
};

} // namespace tomba1

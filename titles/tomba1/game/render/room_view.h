// room_view.h — where the view of a Tomba! 1 model room stops under a widening (issue 0017).
//
// A room's camera stops where its model still fills the 4:3 picture. Where the model fills that edge from top to
// bottom, nothing lies past its end but the clear colour, so the widened view stops at the end and gives the columns
// to its other side; a room too narrow for that ends in black sides. An end that shows sky or water past the model,
// or that AreaModelEnds carries on, does not stop the view.
#pragma once

#include "area_model_polygons.h"
#include "horizontal_margins.h"

#include <array>
#include <cstdint>
#include <vector>

class Core;

namespace tomba1 {

class RoomView {
public:
  // Once a frame, after the link listed the blocks of the room model at `model`: measures an end the view nears.
  void measure(Core &core, std::uint32_t model);
  // The columns the view may reach beyond the buffer on each side.
  [[nodiscard]] psx::present::HorizontalMargins reach(Core &core) const;

private:
  // An end: the columns the model still fills past the 4:3 edge with the camera at its limit, and how many more each
  // unit away from it adds.
  struct End {
    bool measured = false;
    bool stops = false;
    double columns = 0.0;
    double perUnit = 1.0;
  };
  struct Room {
    std::uint32_t model = 0;
    std::uint32_t place = 0; // area and section
    std::array<std::int16_t, 9> rotation{};
    std::int32_t depth = 0;
    bool operator==(const Room &) const = default;
  };

  static End measureEnd(Core &core, const std::vector<ModelPolygon> &polygons, bool left);

  Room room_;
  std::array<End, 2> ends_{};
};

} // namespace tomba1

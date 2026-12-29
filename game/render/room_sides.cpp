// game/render/room_sides.cpp — RoomSides. See room_sides.h.
#include "room_sides.h"

#include "camera/camera_state.h"
#include "camera_lattice.h"
#include "core.h"
#include "frame/frame_cut.h"
#include "gte_registers.h"
#include "horizontal_visibility_cull.h"
#include "wide_window.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace tomba::render {
namespace {

using psx::present::HorizontalMargins;
using psx::present::kUnboundedPicture;

struct Span {
  std::int32_t low;
  std::int32_t high;
  [[nodiscard]] bool holds(std::int32_t at) const {
    return at >= low && at <= high;
  }
};

// A room in the world, and the upright edge its model ends at on the picture's right.
struct Room {
  std::uint8_t area;
  Span x, y, z;
  std::int32_t edgeX, edgeZ;
};

// 4/6, the wheel room (node 0x8011A164, model 0x801BE684 at (2816, -11200, 12672)): open towards the camera at x 3616,
// where its right wall ends. Its left wall ends more than 400 columns past the picture's left edge.
constexpr std::array kRooms{Room{.area = 4,
                                 .x = {.low = 2144, .high = 3616},
                                 .y = {.low = -12736, .high = -11200},
                                 .z = {.low = 11616, .high = 14208},
                                 .edgeX = 3616,
                                 .edgeZ = 13728}};

std::int32_t whole(Core &core, std::uint32_t fixedWord) {
  return core.mem_r16s(fixedWord + 2u);
}

// The leftmost column of the room's edge inside the picture's rows; none shows: unbounded.
int edgeColumn(Core &core, const Room &room) {
  constexpr std::uint32_t kTranslation = 0x14u;
  constexpr double kCentreX = wide_window::kGuestWidth / 2.0;
  constexpr double kCentreY = horizontal_cull::kGuestFrameHeight / 2.0;
  constexpr int kSteps = 32;
  const double focal = core.gte().readControl(psx::gte::kH) & 0xFFFFu;
  const auto place = [&](std::uint32_t row, double y) {
    const std::uint32_t words = CameraLattice::kCameraMatrix + (row * 6u);
    return (((core.mem_r16s(words) * static_cast<double>(room.edgeX)) + (core.mem_r16s(words + 2u) * y) +
             (core.mem_r16s(words + 4u) * static_cast<double>(room.edgeZ))) /
            4096.0) +
           static_cast<std::int32_t>(core.mem_r32(CameraLattice::kCameraMatrix + kTranslation + (row * 4u)));
  };
  double column = kUnboundedPicture;
  for (int n = 0; n <= kSteps; ++n) {
    const double y = room.y.low + ((room.y.high - room.y.low) * static_cast<double>(n) / kSteps);
    const double depth = place(2, y);
    if (depth <= 0.0) {
      continue;
    }
    const double row = kCentreY + (focal * place(1, y) / depth);
    if (row >= 0.0 && row <= horizontal_cull::kGuestFrameHeight) {
      column = std::min(column, kCentreX + (focal * place(0, y) / depth));
    }
  }
  return static_cast<int>(std::floor(column));
}

} // namespace

HorizontalMargins RoomSides::reach(Core &core) {
  HorizontalMargins margins{.left = kUnboundedPicture, .right = kUnboundedPicture};
  const std::uint8_t area = core.mem_r8(FrameCut::kAreaByte);
  for (const Room &room : kRooms) {
    if (room.area == area && room.x.holds(whole(core, camera::kMasterX)) &&
        room.y.holds(whole(core, camera::kMasterY)) && room.z.holds(whole(core, camera::kMasterZ))) {
      margins.right = std::max(edgeColumn(core, room) - wide_window::kGuestWidth, 0);
    }
  }
  return margins;
}

} // namespace tomba::render

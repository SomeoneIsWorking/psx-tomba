// dev_camera_limit.h — Tomba! 1's debug route to a room's camera limit, through the game's own camera clamp.
#pragma once

#include <cstdint>
#include <string>

class Core;

namespace tomba1 {

// Holds the camera at the section's left or right limit: at each frame boundary the camera x (16.16, through
// CAMERA_SCROLL 0x800A38B8 +0x34) and both its x bounds (+0x2C minX, +0x2E maxX) are set to that limit from the
// section's bounds (SECTION_CAMERA_BOUNDS 0x8007B680[area][section]: minX, maxX, minY, maxY), so the follow
// (cameraFollowPlayerX 0x8002A798's clamp) holds it there; off puts the bounds back and the follow returns.
class DevCameraLimit {
public:
  enum class Side : std::uint8_t { Off, Left, Right };
  inline static constexpr const char *kSideNames[] = {"off", "left", "right"};

  std::string arm(Core &core, Side side);
  void applyArmed(Core &core);

private:
  Side side_ = Side::Off;
  bool restore_ = false;
};

} // namespace tomba1

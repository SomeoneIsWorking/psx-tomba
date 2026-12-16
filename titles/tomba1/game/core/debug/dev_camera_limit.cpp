#include "dev_camera_limit.h"

#include "core.h"
#include "dev_warp.h"

#include <lucent/log.h>

namespace tomba1 {
namespace {

constexpr std::uint32_t kCameraMinX = 0x800A38B8u + 0x2Cu;
constexpr std::uint32_t kCameraMaxX = 0x800A38B8u + 0x2Eu;
// The camera x the follow steps (16.16) is reached through +0x34.
constexpr std::uint32_t kCameraXPointer = 0x800A38B8u + 0x34u;
constexpr std::uint32_t kSectionCameraBounds = 0x8007B680u;
constexpr std::uint32_t kCurrentSection = DevWarp::kCurrentArea + 2u;

std::uint32_t sectionBounds(Core &core) {
  const std::uint32_t area = core.mem_r16(DevWarp::kCurrentArea);
  return core.mem_r32(kSectionCameraBounds + area * 4u) + core.mem_r16(kCurrentSection) * 8u;
}

} // namespace

std::string DevCameraLimit::arm(Core &core, Side side) {
  if (!DevWarp::fieldRunning(core)) {
    return "refused: the field is not running";
  }
  restore_ = side_ != Side::Off && side == Side::Off;
  side_ = side;
  return lucent::format("ok: camera {}", kSideNames[static_cast<int>(side)]);
}

void DevCameraLimit::applyArmed(Core &core) {
  if (!DevWarp::fieldRunning(core) || (side_ == Side::Off && !restore_)) {
    return;
  }
  const std::uint32_t bounds = sectionBounds(core);
  const std::uint16_t minX = core.mem_r16(bounds);
  const std::uint16_t maxX = core.mem_r16(bounds + 2u);
  const std::uint16_t held = side_ == Side::Left ? minX : maxX;
  core.mem_w16(kCameraMinX, side_ == Side::Off ? minX : held);
  core.mem_w16(kCameraMaxX, side_ == Side::Off ? maxX : held);
  if (side_ != Side::Off) {
    core.mem_w32(core.mem_r32(kCameraXPointer), static_cast<std::uint32_t>(held) << 16);
  }
  restore_ = false;
}

} // namespace tomba1

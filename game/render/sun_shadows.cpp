// game/render/sun_shadows.cpp — SunShadows. See sun_shadows.h.
#include "render/sun_shadows.h"

#include "camera/camera_state.h"
#include "camera/cutscene_camera.h"
#include "core.h"
#include "entry/mod_settings.h"
#include "gte_registers.h"
#include "guest_redraw.h"
#include "render/camera_lattice.h"
#include "render/seaside_sun.h"
#include "world/area_entries.h"

#include <lucent/log.h>

#include <array>
#include <cmath>
#include <cstdint>

namespace tomba::render {
namespace {

constexpr std::uint32_t kSeasideArea = 0;
// The look-at's eye then target, X Y Z, 16.16.
constexpr std::uint32_t kEye = camera::kCamScratch;
constexpr std::uint32_t kTarget = camera::kCamScratch + 12u;
// The light's camera stands this many times the camera's distance from what it looks at, so its draw keeps the field.
constexpr double kSunDistance = 3.0;
constexpr float kStrength = 0.45F;
// Half the shadow map's width across the sun, in world units: the field in view and its draw distance.
constexpr float kReach = 6144.0F;
constexpr double kFixed = 65536.0;
constexpr double kRotationOne = 4096.0;

double fixedWord(Core &core, std::uint32_t address) {
  return static_cast<double>(static_cast<std::int32_t>(core.mem_r32(address))) / kFixed;
}

} // namespace

std::optional<psx::present::ShadowLight> SunShadows::aim(Core &core, psx::present::GuestRedraw &redraw) const {
  if (!ModSettings::sunShadows() || !ModSettings::seaAndSky() || AreaEntries::current(core) != kSeasideArea) {
    return std::nullopt;
  }
  std::array<double, 3> target{};
  double distance = 0.0;
  for (std::uint32_t axis = 0; axis < 3; ++axis) {
    target.at(axis) = fixedWord(core, kTarget + 4u * axis);
    const double reach = fixedWord(core, kEye + 4u * axis) - target.at(axis);
    distance += reach * reach;
  }
  distance = std::sqrt(distance) * kSunDistance;
  const double sunLength = std::hypot(kSeasideSun[0], kSeasideSun[1], kSeasideSun[2]);
  for (std::uint32_t axis = 0; axis < 3; ++axis) {
    const double eye = target.at(axis) + kSeasideSun.at(axis) / sunLength * distance;
    redraw.writeWord(kEye + 4u * axis,
                     static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(eye * kFixed))));
  }
  const std::array lookAt{camera::kCameraObject};
  if (!redraw.run(camera::CutsceneCamera::kLookAt, lookAt)) {
    lucent::warn("shadow", "the look-at from the sun refused");
    return std::nullopt;
  }
  psx::present::ShadowLight light{.strength = kStrength, .reach = kReach};
  for (std::uint32_t i = 0; i < 9; ++i) {
    const std::uint32_t address = CameraLattice::kCameraMatrix + 2u * i;
    light.camera.rotation.at(i) = static_cast<float>(static_cast<std::int16_t>(core.mem_r16(address)) / kRotationOne);
  }
  for (std::uint32_t axis = 0; axis < 3; ++axis) {
    const std::uint32_t address = CameraLattice::kCameraMatrix + 0x14u + 4u * axis;
    light.camera.translation.at(axis) = static_cast<float>(static_cast<std::int32_t>(core.mem_r32(address)));
  }
  psx::cpu::Gte &gte = core.gte();
  light.camera.focal = static_cast<float>(gte.readControl(psx::gte::kH) & 0xFFFFu);
  light.camera.centreX = static_cast<float>(static_cast<std::int32_t>(gte.readControl(psx::gte::kOfx)) / kFixed);
  light.camera.centreY = static_cast<float>(static_cast<std::int32_t>(gte.readControl(psx::gte::kOfy)) / kFixed);
  return light;
}

} // namespace tomba::render

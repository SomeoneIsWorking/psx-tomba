// game/render/sun_shadows.cpp — SunShadows. See sun_shadows.h.
#include "render/sun_shadows.h"

#include "camera/camera_state.h"
#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "render/seaside_sun.h"
#include "world/area_entries.h"

#include <lucent/log.h>
#include <lucent/rotation.h>

#include <array>
#include <cmath>
#include <cstdint>

namespace tomba::render {
namespace {

constexpr std::uint32_t kSeasideArea = 0;
// The look-at's eye then target, X Y Z, 16.16.
constexpr std::uint32_t kEye = camera::kCamScratch;
constexpr std::uint32_t kTarget = camera::kCamScratch + 12u;
// The light's camera stands this many times the camera's distance from what it looks at.
constexpr double kSunDistance = 3.0;
constexpr float kStrength = 0.45F;
// Half the shadow map's width across the sun, in world units: the field in view and its draw distance.
constexpr float kReach = 6144.0F;
constexpr double kFixed = 65536.0;
// World Y points down.
constexpr lucent::rotation::Vector3 kUp{0.0, -1.0, 0.0};

double fixedWord(Core &core, std::uint32_t address) {
  return static_cast<double>(static_cast<std::int32_t>(core.mem_r32(address))) / kFixed;
}

} // namespace

std::optional<psx::present::ShadowScene> SunShadows::scene(Core &core) {
  if (!ModSettings::sunShadows() || !ModSettings::seaAndSky() || AreaEntries::current(core) != kSeasideArea) {
    return std::nullopt;
  }
  const std::optional<lucent::rotation::Matrix3> rotation =
      lucent::rotation::look_along({-kSeasideSun[0], -kSeasideSun[1], -kSeasideSun[2]}, kUp);
  if (!rotation) {
    lucent::error("shadow", "the sun's direction is parallel to the world's up");
    std::abort();
  }
  std::array<double, 3> eye{};
  double distance = 0.0;
  for (std::uint32_t axis = 0; axis < 3; ++axis) {
    eye.at(axis) = fixedWord(core, kTarget + 4u * axis);
    const double reach = fixedWord(core, kEye + 4u * axis) - eye.at(axis);
    distance += reach * reach;
  }
  distance = std::sqrt(distance) * kSunDistance;
  const double sunLength = std::hypot(kSeasideSun[0], kSeasideSun[1], kSeasideSun[2]);
  for (std::uint32_t axis = 0; axis < 3; ++axis) {
    eye.at(axis) += kSeasideSun.at(axis) / sunLength * distance;
  }
  psx::present::ShadowScene scene{.light = {.strength = kStrength, .reach = kReach}};
  for (std::size_t r = 0; r < 3; ++r) {
    double translation = 0.0;
    for (std::size_t c = 0; c < 3; ++c) {
      scene.light.camera.rotation.at((r * 3) + c) = static_cast<float>(rotation->at(r).at(c));
      translation -= rotation->at(r).at(c) * eye.at(c);
    }
    scene.light.camera.translation.at(r) = static_cast<float>(translation);
  }
  scene.placed.push_back({.mesh = casters_.world(core), .rotation = {1, 0, 0, 0, 1, 0, 0, 0, 1}, .translation = {}});
  casters_.addOutsideView(core, eng(&core).cull.outsideView(), scene.placed);
  return scene;
}

} // namespace tomba::render

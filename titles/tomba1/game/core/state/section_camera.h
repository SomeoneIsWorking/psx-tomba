// section_camera.h — Tomba! 1's camera limits for the current section.
#pragma once

#include "core.h"
#include "dev_warp.h"

#include <cstdint>

namespace tomba1 {

// SECTION_CAMERA_BOUNDS 0x8007B680[area][section]: minX, maxX, minY, maxY, of the 4:3 view's centre.
struct SectionCamera {
  std::int16_t minX = 0;
  std::int16_t maxX = 0;
  std::int16_t minY = 0;
  std::int16_t maxY = 0;

  static SectionCamera current(Core &core) {
    constexpr std::uint32_t kBounds = 0x8007B680u;
    constexpr std::uint32_t kCurrentSection = DevWarp::kCurrentArea + 2u;
    const std::uint32_t area = core.mem_r16(DevWarp::kCurrentArea);
    const std::uint32_t bounds = core.mem_r32(kBounds + area * 4u) + core.mem_r16(kCurrentSection) * 8u;
    return {.minX = static_cast<std::int16_t>(core.mem_r16(bounds)),
            .maxX = static_cast<std::int16_t>(core.mem_r16(bounds + 2u)),
            .minY = static_cast<std::int16_t>(core.mem_r16(bounds + 4u)),
            .maxY = static_cast<std::int16_t>(core.mem_r16(bounds + 6u))};
  }
};

} // namespace tomba1

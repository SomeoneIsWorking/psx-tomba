// game/render/seaside_sun.h — the seaside field's sun under the real sky (plans 0061, 0069).
#pragma once

#include <array>

namespace tomba::render {

// Toward the sun, world space (Y down): low over the sea, ahead of the opening shore's camera.
inline constexpr std::array<double, 3> kSeasideSun{-0.692, -0.07, 0.702};

} // namespace tomba::render

// game/render/seaside_sun.h — the seaside field's sun under the real sky (plans 0061, 0069).
#pragma once

#include <array>

namespace tomba::render {

// Toward the sun, world space (Y down): 60 degrees up over the sea, above the field camera's view.
inline constexpr std::array<double, 3> kSeasideSun{-0.351, -0.866, 0.356};

} // namespace tomba::render

// game/world/ground_surface.h — GroundSurface: the drawn ground of an area's ground map, as heights over world x, z.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

class Core;

namespace tomba {

class GroundSurface {
public:
  // Every upward-facing triangle of the ground records the area's ground map lists (tomba2-decomp
  // `a00-sea-and-water.md`, Ground list slots); cards standing on edge (fences, foliage) face no way up.
  explicit GroundSurface(Core &core);

  // The highest drawn ground at (x, z), World Y pointing down; none where no ground is drawn.
  [[nodiscard]] std::optional<std::int32_t> top(std::int32_t x, std::int32_t z) const;

private:
  struct Triangle {
    std::array<std::int32_t, 3> x;
    std::array<std::int32_t, 3> y;
    std::array<std::int32_t, 3> z;
  };
  std::vector<Triangle> triangles_;
};

} // namespace tomba

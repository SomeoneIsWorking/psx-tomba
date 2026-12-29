// area_model_polygons.h — a Tomba! 1 room model's polygons, read from its blocks and written as a block of its own.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

class Core;

namespace tomba1 {

struct ModelVertex {
  std::int16_t x, y, z;
  std::uint8_t u, v;

  bool samePlace(const ModelVertex &other) const {
    return x == other.x && y == other.y && z == other.z;
  }
};

struct ModelPolygon {
  static constexpr std::uint8_t kQuadBit = 0x08u;
  static constexpr std::uint8_t kGouraudBit = 0x10u;
  static constexpr std::uint8_t kBlendBit = 0x02u;

  std::uint16_t clut = 0, tpage = 0;
  std::uint8_t command = 0;
  int corners = 0;
  bool gouraud = false;
  std::array<std::uint32_t, 4> colour{};
  std::array<ModelVertex, 4> v{};
  // The box of its corners and of their texels.
  int x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0, z1 = 0;
  int u0 = 0, u1 = 0, v0 = 0, v1 = 0;

  // Quads list their corners in strip order; this walks them round.
  const int *ring() const {
    static constexpr int kRing3[3] = {0, 1, 2};
    static constexpr int kRing4[4] = {0, 1, 3, 2};
    return corners == 4 ? kRing4 : kRing3;
  }
  bool hasCorner(const ModelVertex &at) const {
    for (int j = 0; j < corners; ++j) {
      if (v[static_cast<std::size_t>(j)].samePlace(at)) {
        return true;
      }
    }
    return false;
  }

  // Every polygon of the model at `model`, x times `side` (1, or -1 to put the right end at the least x); nullopt
  // when a record is not the model kind this reads.
  static std::optional<std::vector<ModelPolygon>> read(Core &core, std::uint32_t model, int side);
};

// Polygons in the model's own block format.
class ModelBlock {
public:
  static constexpr std::uint32_t kGouraudQuadBytes = 52;
  // The four counts, and the four empty groups the drawer reads after them.
  static constexpr std::uint32_t kOverheadBytes = 4u * 4u + 16u;

  // Appends `polygon`, its x times `side`.
  void add(const ModelPolygon &polygon, int side);
  // Fills `out` with the block and zeros after it.
  void write(std::span<std::uint8_t> out) const;

private:
  struct Group {
    std::uint32_t count = 0;
    std::vector<std::uint8_t> records;
  };
  std::array<Group, 4> groups_;
};

} // namespace tomba1

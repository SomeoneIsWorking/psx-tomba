// game/render/shore_water.h — the shore water records A00's entity loop lists, as OpenSea continues them (plan 0061).
//
// The shore water is ground records on the sea plane: the caustic surface (tpage 0x002F, CLUT 0x3AFF, world Y -128)
// at full strength (vertex colour 0x80) inside, fading to 0 at its outer corners into the backdrop behind it
// (tomba2-decomp `docs/notes/a00-sea-and-water.md`). The ground emitter notes each record it draws; one drawn in this
// ordering table's frame or the one before counts, so a record its gates drop (too near the eye) leaves the sea to
// OpenSea.
#pragma once

#include "emit_memory.h"

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace tomba::render {

class ShoreWater {
public:
  // A surface triangle on the sea plane: x, z and the caustics' strength (1 at 0x80) at each corner.
  struct Triangle {
    std::array<double, 3> x;
    std::array<double, 3> z;
    std::array<double, 3> strength;
    double minX, maxX, minZ, maxZ;
  };

  // The ground emitter drew the GT3 or GT4 record at `record` into the active ordering table.
  void note(const psx::present::EmitMemory &memory, std::uint32_t record, bool quad);
  // The surface's strength at (x, z) where the drawn records cover it, 0 off them.
  [[nodiscard]] double strength(double x, double z) const;

private:
  struct Drawn {
    std::uint64_t generation;
    std::vector<Triangle> triangles;
  };
  std::unordered_map<std::uint32_t, Drawn> records_;
  std::uint32_t ot_ = 0;
  std::uint64_t generation_ = 0;
};

} // namespace tomba::render

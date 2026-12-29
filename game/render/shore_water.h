// game/render/shore_water.h — the shore water records A00's entity loop lists, as OpenSea continues them (plan 0061).
//
// The shore water is ground records on the sea plane: the caustic surface (tpage 0x002F, CLUT 0x3AFF, world Y -128)
// at full strength (vertex colour 0x80) inside, fading to 0 at its outer corners into the backdrop behind it
// (tomba2-decomp `docs/notes/a00-sea-and-water.md`). The ground emitter notes each record it draws; one drawn in this
// ordering table's frame or the one before counts, a record too near the eye included once ClippedWater drew its part
// in view.
#pragma once

#include "emit_memory.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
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

  // A square lattice of `side` corners a row, corner (i, k) at ((first.i + i) * spacing, (first.k + k) * spacing).
  struct Lattice {
    std::int64_t i;
    std::int64_t k;
    std::size_t side;
    double spacing;
  };
  // Aims latticeStrength at `lattice`, keeping each corner it shares with the last one while the records hold.
  void aim(const Lattice &lattice);
  // strength() at the aimed lattice's corner (i, k), computed once per corner.
  [[nodiscard]] double latticeStrength(std::size_t i, std::size_t k);

  // A drawn seabed record's corners, round the polygon. It covers the continued surface over it when it sorts nearer.
  struct Seabed {
    std::uint64_t generation;
    std::array<std::array<double, 3>, 4> corners; // x, y, z
    std::size_t count;
  };
  [[nodiscard]] const std::unordered_map<std::uint32_t, Seabed> &seabeds() const {
    return seabeds_;
  }

private:
  void noteSeabed(const psx::present::EmitMemory &memory, std::uint32_t record, bool quad);

  struct Drawn {
    std::uint64_t generation;
    std::vector<Triangle> triangles;
  };
  std::unordered_map<std::uint32_t, Drawn> records_;
  std::unordered_map<std::uint32_t, Seabed> seabeds_;
  std::uint32_t ot_ = 0;
  std::uint64_t generation_ = 0;
  // Bumped whenever records_ gains or loses a record, which is all strength() reads.
  std::uint64_t revision_ = 0;
  Lattice lattice_{};
  std::uint64_t latticeRevision_ = 0;
  std::vector<std::optional<double>> latticeStrengths_; // row by row; empty until computed
};

} // namespace tomba::render

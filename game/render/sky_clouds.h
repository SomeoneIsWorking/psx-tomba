// game/render/sky_clouds.h — the backdrop grid's cloud sprites as 3D clouds over the real sky (plan 0061).
//
// The grid's panorama lies at infinity: its scroll is the camera's yaw and pitch (tomba2-decomp
// `docs/notes/field-tile-grid.md`), so each map texel stands at one world direction. Its painted horizon (the top of
// the first row the sea's palette cycle animates) stands below level, the sea's horizon dip the sky op curves the sea
// to. Each run of cloud cells in the sky rows (the cells that differ from their row's plain sky) is one cloud, and runs
// of the same tiles are copies of one sprite. Its form is that sprite made 3D: the texels that differ from the plain
// sky's, filled with lobes (spheres) largest first, a smaller one wherever the silhouette bulges, at the sprite's own
// size, standing at a fixed distance round the eye in the direction the sprite stood over the painted horizon. The
// low cumulus is dense and solid from crown to base; the high band (palette 0) keeps only its streaks' opaque cores,
// in small thin lobes. The clouds drift round the eye by the frame tick,
// one panorama repeat over the tick's wrap, so the drift carries over it.
#pragma once

#include "emit_memory.h"
#include "frame_record.h"

#include <array>
#include <cstdint>
#include <vector>

namespace tomba::render {

class SkyClouds {
public:
  // The eye this frame: its place (world x and z) and height over the sea (world units), and the projection's focal
  // length and centre row.
  struct View {
    double eyeX;
    double eyeZ;
    double eyeHeight;
    double focal;
    double centreY;
  };
  struct Sky {
    psx::present::SkyScene scene; // the clouds, in sky space (world X and Z, Y up from the sea under the eye)
    double horizonDip = 0.0;      // radians the painted horizon stands below level
  };
  // Grid `node`'s sky at frame tick `ticks`. The forms are built once a map and atlas, on the first draw that shows
  // them.
  Sky read(const psx::present::EmitMemory &memory, std::uint32_t node, double ticks, const View &view);

private:
  // One sprite's form, in its texels: x across the sprite from its middle, y up from its lowest texel, z toward the
  // viewer; and where its copies stand on the panorama.
  struct Form {
    std::vector<std::array<float, 4>> lobes;
    float boundRadius = 0.0F;
    float boundHeight = 0.0F;
    std::vector<double> centres; // each copy's box's middle column, panorama pixels
    double baseY = 0.0;          // its lowest texel's bottom edge, panorama pixels
    float density = 0.0F;
  };
  // What the forms were built from.
  struct Key {
    std::uint32_t tiles = 0;
    std::uint16_t texPage = 0;
    std::uint16_t clutBase = 0;
    int width = 0;
    int height = 0;
    bool operator==(const Key &) const = default;
  };
  void build(const psx::present::EmitMemory &memory, std::uint32_t node);

  Key key_;
  std::vector<Form> forms_;
  double horizonY_ = 0.0; // the painted horizon, panorama pixels
};

} // namespace tomba::render

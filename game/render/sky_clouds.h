// game/render/sky_clouds.h — the backdrop grid's cloud sprites as 3D clouds over the real sky (plan 0061).
//
// The grid's panorama lies at infinity: its scroll is the camera's yaw and pitch (tomba2-decomp
// `docs/notes/field-tile-grid.md`), so each map texel stands at one world direction. Its painted horizon (the top of
// the first row the sea's palette cycle animates) stands below level, the sea's horizon dip the sky op curves the sea
// to. Each run of cloud cells in the sky rows (the cells that differ from their row's plain sky) is one cloud's slot:
// where it stands over the painted horizon and how wide and tall its painted texels are, at a fixed distance round the
// eye. The host fills each slot with a cloud of its own, its seed keyed to the slot's cell and panorama repeat: the low
// rows cumulus, the high band (palette 0) altocumulus. The clouds drift round the eye by the frame tick, one panorama
// repeat over the tick's wrap, so the drift carries over it.
#pragma once

#include "emit_memory.h"
#include "frame_record.h"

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
  // Grid `node`'s sky at frame tick `ticks`. The slots are read once a map and atlas, on the first draw that shows
  // them.
  Sky read(const psx::present::EmitMemory &memory, std::uint32_t node, double ticks, const View &view);

private:
  // One cloud's place on the panorama (pixels) and its painted size (texels).
  struct Slot {
    double centre = 0.0; // its box's middle column
    double baseY = 0.0;  // its lowest texel's bottom edge
    double width = 0.0;
    double height = 0.0;
    psx::present::SkyScene::Kind kind = psx::present::SkyScene::kNone;
    std::uint32_t key = 0; // its first cell, which keys its seed
  };
  // What the slots were read from.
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
  std::vector<Slot> slots_;
  double horizonY_ = 0.0; // the painted horizon, panorama pixels
};

} // namespace tomba::render

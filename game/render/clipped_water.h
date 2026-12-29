// game/render/clipped_water.h — water polygons cut in view space, as host packets among the ground's own.
#pragma once

#include "emit_memory.h"
#include "gp0_primitive_decode.h"
#include "list_job.h"
#include "view_clip.h"

#include <array>
#include <cstdint>
#include <optional>

class Core;

namespace tomba::render {

class ClippedWater {
public:
  struct Texture {
    std::uint16_t clut;
    std::uint16_t texPage;
  };

  // A GP0 GT3 of `code` with three of a placed polygon's points.
  static psx::gpu::PacketBuffer<9> triangle(const ViewClip::Projection &projection,
                                            const std::array<const ClipPoint *, 3> &points,
                                            const Texture &texture,
                                            std::uint32_t code);
  // The packet vertex of a placed point.
  static psx::gte::ProjectedVertex vertex(const ViewClip::Projection &projection, const ClipPoint &point);
  // The ground bucket a ground leaf sorts a placed quad to (AVSZ4, then the bucket compression); nearer than the
  // nearest, the nearest; none past the farthest, where the backdrop already lies. Writes the GTE's SZ and OTZ.
  static std::optional<std::uint32_t> groundBucket(Core &core, const ClipPolygon &quad);

  // A ground record placed in view space, its corners round the polygon, and its texel range {u0, v0, u1, v1}.
  struct Placed {
    ViewClip::Projection projection;
    ClipPolygon polygon;
    std::array<std::uint8_t, 4> texels;
  };
  // Leaves the GTE as it found it.
  static Placed place(const psx::present::EmitMemory &memory, std::uint32_t record, bool quad);
  // The part of `placed` in the draw window; empty when it faces away.
  static ClipPolygon shown(Core &core, const Placed &placed, double nearest = ViewClip::kGteNearest);

  // Whether the ground record at `record` is the shore's caustic surface.
  static bool isShoreSurface(const psx::present::EmitMemory &memory, std::uint32_t record);
  // Whether it is the opaque seabed under that surface.
  static bool isShoreSeabed(const psx::present::EmitMemory &memory, std::uint32_t record);
  // The part in view of a shore surface record the ground emitter dropped though it faces the eye, as when the eye
  // swims among its corners, so the record's own water reaches the eye (issue 0087). False when none of it shows.
  static bool
  drawDropped(const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, bool quad);
};

} // namespace tomba::render

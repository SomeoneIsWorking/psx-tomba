// game/render/clipped_ground.h — ground polygons beside the eye, cut in view space, as host packets among the ground's.
#pragma once

#include "emit_memory.h"
#include "list_job.h"

#include <cstdint>

namespace tomba::render {

class ClippedGround {
public:
  // The part in view of a ground record whose projection has a GTE error: a corner beside or behind the eye, for which
  // the guest drops the whole record and leaves a hole. Only where the picture is wider than the guest's; 4:3 keeps
  // retail's picture (issue 0193, as 0174 for A03).
  static void
  drawErrored(const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, bool quad);

  // For emitModelList: the record its emitter just dropped, when the lists are an area's ground (SceneryWalk) and a
  // GTE error dropped it. Not for lists whose colours the emitter lights: the records hold them unlit.
  static void
  drawDropped(const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, bool quad);
  void walk(bool walking) {
    walking_ = walking;
  }

private:
  bool walking_ = false;
};

} // namespace tomba::render

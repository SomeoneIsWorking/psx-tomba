// game/render/host_record.h — a model triangle the host projected, walked through a list emitter's record steps in
// place of a guest record (psxport plan 0204).
//
// It answers the step names ModelPacket answers (and the overlay leaf's triangle reads), from values: its corners'
// projections, made once per mesh point by PlayerModel, its source record's code, flags, CLUT and page, and its own
// 8-bit corner colours, which no emitter mask cuts to nibbles. Nothing reaches guest memory: link() hands the packet to
// PlayerModel. Rules that read the source record (x-hide, a sorted GT4 dropped) read the guest record it came from.
#pragma once

#include "emit_memory.h"
#include "gte_state.h"
#include "model_packet.h"
#include "projected_vertex.h"

#include <array>
#include <cstdint>
#include <vector>

namespace psx::present {
class ScreenCull;
}

namespace tomba::render {

// A host model packet waiting to join the OT: a POLY_GT3's words after its tag and their places.
struct HostPacket {
  static constexpr std::uint32_t kWords = 9;
  std::uint32_t ot = 0;
  std::uint32_t bucket = 0;
  std::uint32_t site = 0;
  std::array<std::uint32_t, kWords> words{};
  std::array<psx::gte::WordPlace, kWords> places{};
};

class HostRecord {
public:
  static constexpr bool kTriangleOnly = true;

  struct Corner {
    psx::gte::ProjectedVertex vertex;
    std::uint16_t depth;     // SZ
    std::uint32_t flags;     // FLAG raised projecting it
    std::uint32_t lastFlags; // and as RTPT's corner 2
    std::array<std::int16_t, 3> point;
    std::uint32_t colour; // 0x00BBGGRR
    std::uint16_t uv;
    float u, v; // the texel fraction past `uv`
  };
  // The guest record a triangle came from.
  struct Source {
    std::uint32_t record;
    bool quad;
    std::uint32_t code; // the GT3 command byte
    std::uint32_t flags;
    std::uint16_t clut;
    std::uint16_t page;
  };
  HostRecord(const psx::present::EmitMemory &memory,
             const Source &source,
             const std::array<Corner, 3> &corners,
             std::uint32_t site,
             std::vector<HostPacket> &out);

  std::uint32_t flags() const {
    return mSource.flags;
  }
  bool sourceQuad() const {
    return mSource.quad;
  }
  bool hiddenByX(const ModelXHide &rule) const;

  // ModelPacket's steps. Colour masks do not apply: the corners keep their 8-bit colours.
  bool projectGt3(std::uint32_t colourMask, const psx::present::ScreenCull &visible, bool twoSided = false) const;
  void stageDepths(std::uint32_t /*address*/) const {}
  void depth(ModelDepth mode, std::uint32_t /*staged*/) const;
  void depthFromRegisters(ModelDepth mode) const {
    depth(mode, 0u);
  }
  void biasBucket(std::int32_t bias) const;
  void clampNear(const NearClamp &clamp) const;
  std::int32_t bucket(std::int32_t bandBias = 0) const;
  void setBucket(std::int32_t bucket) const {
    mBucket = bucket;
  }
  void storeLastUv() const {}
  void scrollUv(std::uint32_t u, std::uint32_t v) const;
  // Adds `delta` to the UV halfword at packet offset `offset` (ModelPacket::kUv), carrying from u into v as the
  // guest's halfword add does.
  void addUvHalfword(std::uint32_t offset, std::int16_t delta) const;
  void shade(const ModelPacket::ShadeArgs &args) const;
  void cueByDepth(int corner, std::uint32_t /*staged*/) const;
  void cueByBucket(int corner) const;
  void cueByFocusDistance(int corner) const;
  std::array<std::int16_t, 3> modelPoint(int corner) const {
    return mCorners[static_cast<std::size_t>(corner)].point;
  }
  psx::gte::ProjectedVertex vertex(int corner) const {
    return mCorners[static_cast<std::size_t>(corner)].vertex;
  }
  void setVertex(int corner, const psx::gte::ProjectedVertex &vertex) const {
    mCorners[static_cast<std::size_t>(corner)].vertex = vertex;
  }
  void link(std::uint32_t orderingTable) const;

  // The overlay leaf's reads of its triangle after RTPT.
  bool failed() const;
  bool facesAway() const;
  std::array<psx::gte::ProjectedVertex, 3> screen() const;
  std::uint16_t averageDepth() const;
  std::array<std::int32_t, 3> depths() const;

private:
  psx::present::EmitMemory mMemory;
  Source mSource;
  mutable std::array<Corner, 3> mCorners;
  std::uint32_t mSite;
  std::vector<HostPacket> &mOut;
  mutable std::int32_t mBucket = 0; // the bucket stage
};

} // namespace tomba::render

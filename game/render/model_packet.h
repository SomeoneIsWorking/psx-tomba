// game/render/model_packet.h — the record-to-packet steps every guest GT3/GT4 model list emitter shares.
//
// Each emitter (lit_model_emitter.h, unlit_model_emitter.h, sway_model_emitter.h) takes (a0 = record
// list, a1 = OT base, a2 = count, a3) and returns the address past the list in v0. Per record it projects
// the corners, rejects on GTE overflow, back face or the screen cull, picks a depth, compresses it into an
// OT bucket and links one POLY_GT3 (10 words) or POLY_GT4 (13 words) packet from the pool. The bodies
// differ in the order of those steps, the scratch words they stage through and what they add (lighting,
// sway, UV scroll); the steps themselves are owned here once. A rejected record's packet writes stay in
// the pool unlinked, as in the guest.
#pragma once

#include "clipped_ground.h"
#include "core.h"
#include "emit_memory.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"
#include "list_job.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace psx::present {
class ScreenCull;
}

namespace tomba::render {

// A model block's record lists: its GT3 records, then its GT4 records (FUN_800803DC, FUN_80146478, FUN_801401B8).
enum class ModelList : std::uint8_t { Gt3, Gt4 };

// Record offsets of one corner's s16 model coordinates and of its u, v bytes.
struct ModelCorner {
  std::uint32_t x, y, z;
  std::uint32_t uv;
};

// A GT3 or GT4 record and its packet.
struct ModelShape {
  ModelList list;
  std::uint32_t recordBytes;
  std::uint32_t packetBytes;
  std::uint32_t packetWords;
  std::array<ModelCorner, 4> corners;
  int cornerCount;
  std::uint32_t firstDepth; // the first SZ register the depth reads
  std::uint32_t average;    // AVSZ3 or AVSZ4
  std::uint32_t triangle;   // record offset of corner 0's VXY
};

inline constexpr ModelShape kModelGt3{
    ModelList::Gt3,
    0x24u,
    0x28u,
    9u,
    {{{0x10u, 0x12u, 0x14u, 0x08u}, {0x18u, 0x1Au, 0x16u, 0x0Cu}, {0x1Cu, 0x1Eu, 0x20u, 0x22u}, {}}},
    3,
    psx::gte::kSz1,
    psx::gte::kAvsz3,
    0x10u};
inline constexpr ModelShape kModelGt4{ModelList::Gt4,
                                      0x2Cu,
                                      0x34u,
                                      12u,
                                      {{{0x14u, 0x16u, 0x18u, 0x08u},
                                        {0x1Cu, 0x1Eu, 0x1Au, 0x0Cu},
                                        {0x20u, 0x22u, 0x24u, 0x10u},
                                        {0x28u, 0x2Au, 0x26u, 0x12u}}},
                                      4,
                                      psx::gte::kSz0,
                                      psx::gte::kAvsz4,
                                      0x14u};

// Scratch words the GTE flag/MAC0 and the OT bucket are staged through.
struct ModelStage {
  std::uint32_t gte;
  std::uint32_t bucket;
};

inline constexpr ModelStage kOverlayStage{0x1F800000u, 0x1F800004u};
inline constexpr ModelStage kResidentStage{0x1F800080u, 0x1F800084u};

// Where the lit and A01 emitters stage the SZ values their depth reads.
inline constexpr std::uint32_t kDepthStage = 0x1F800084u;

// Colour word masks: the GPU ignores each channel's low nibble; the code byte survives only in the first.
inline constexpr std::uint32_t kColourMask = 0x00F0F0F0u;
inline constexpr std::uint32_t kColourCodeMask = 0xFFF0F0F0u;

enum class ModelDepth : std::uint8_t { Average, Farthest, Nearest };

// The flag bit that hides an A01 record while the scratchpad word 0x1F80009C is set.
inline constexpr std::uint32_t kHideFlag = 0x40u;
inline constexpr std::uint32_t kHideWord = 0x1F80009Cu;
// While 0x1F80009C is set, A0E's arena keeps a GT3 whose corner 2, or a GT4 whose corner 0 or 1, lies past model x
// `gt3`/`gt4`.
struct ModelXHide {
  bool active;
  std::int32_t gt3;
  std::int32_t gt4;
};
inline constexpr ModelXHide kNoXHide{false, 0, 0};

// The bucket depth a near record is pulled to.
inline constexpr std::int32_t kNearDepth = 0x28;
// Adds `lift` to the bucket depth, then moves a depth within `reach` in front of kNearDepth onto it.
struct NearClamp {
  std::int32_t lift;
  std::uint32_t reach;
};
inline constexpr NearClamp kNoNearClamp{0, 0u};

// One record's packet.
class ModelPacket {
public:
  // The record read and the packet written.
  struct Placement {
    std::uint32_t record;
    std::uint32_t packet;
  };
  ModelPacket(const psx::present::EmitMemory &memory,
              const ModelShape &shape,
              const Placement &placement,
              ModelStage stage);

  // A guest record may be either shape; a host record is always a triangle.
  static constexpr bool kTriangleOnly = false;
  std::uint32_t record() const {
    return mRecord;
  }
  bool sourceQuad() const {
    return mShape.list == ModelList::Gt4;
  }
  std::uint32_t packet() const {
    return mPacket;
  }
  // The record's second colour word's top byte: depth mode and per-emitter flags.
  std::uint32_t flags() const;

  // GT3: RTPT, flag, back face (none when `twoSided`), cull; the packet's colours (`colourMask`), UVs and SXYs.
  bool projectGt3(std::uint32_t colourMask, const psx::present::ScreenCull &visible, bool twoSided = false) const;
  struct ProjectGt4Args {
    std::uint32_t firstColourMask;
    std::uint32_t colourMask;
    const psx::present::ScreenCull &visible;
  };
  // GT4 with corners 0..2 by RTPT then corner 3 by RTPS.
  bool projectGt4(const ProjectGt4Args &args) const;
  // GT4 with corner 3 by RTPS first (the resident emitter).
  bool projectGt4CornerThreeFirst(std::uint32_t colourMask, const psx::present::ScreenCull &visible) const;

  // The record's SZ values, one word per corner from `address`.
  void stageDepths(std::uint32_t address) const;
  // The depth into the bucket stage: AVSZ, or the farthest/nearest of the SZ words at `staged`, / 4.
  void depth(ModelDepth mode, std::uint32_t staged) const;
  // The same depth from the GTE's SZ registers, staging nothing.
  void depthFromRegisters(ModelDepth mode) const;
  // Adds `bias` to the bucket stage, capped at the farthest bucket.
  void biasBucket(std::int32_t bias) const;
  [[nodiscard]] static std::int32_t biased(std::int32_t depth, std::int32_t bias);
  // The near clamp on the bucket stage; nothing for kNoNearClamp.
  void clampNear(const NearClamp &clamp) const;
  [[nodiscard]] static std::int32_t nearClamped(std::int32_t depth, const NearClamp &clamp);
  // Compresses the bucket stage into an OT bucket; kNoBucket outside [4, 0x7FF] (FarGround::bucketOf).
  std::int32_t bucket(std::int32_t bandBias = 0) const;
  // The packet's last UV word(s): GT3 its u16 at record 0x22, GT4 both halves of record 0x10.
  void storeLastUv() const;
  // Adds `u` to every corner's U and `v` to its V, each wrapping in its byte.
  void scrollUv(std::uint32_t u, std::uint32_t v) const;
  // Moves the record to OT bucket `bucket`.
  void setBucket(std::int32_t bucket) const;
  // DPCS: the corner's colour toward the far colour by `intensity`, in place.
  struct ShadeArgs {
    int corner;
    std::int32_t intensity;
  };
  void shade(const ShadeArgs &args) const;
  // Depth cue: shades the corner by its SZ word at `staged` (one word per corner), / 4.
  void cueByDepth(int corner, std::uint32_t staged) const;
  // Depth cue by the bucket stage * 2.
  void cueByBucket(int corner) const;
  // Depth cue by the corner's model vertex distance from the focus point 0x1F800160/162/164: its ground offset turned
  // by the angle halfwords 0x1F8000C0/C2, both axes doubled and the second's negative side again, turned back, an
  // octagonal length * 3/4, plus |dy - 0x100|.
  void cueByFocusDistance(int corner) const;
  [[nodiscard]] static std::int32_t focusIntensity(const psx::present::EmitMemory &memory,
                                                   const std::array<std::int16_t, 3> &point);
  // The corner's model coordinates, and its packet vertex.
  [[nodiscard]] std::array<std::int16_t, 3> modelPoint(int corner) const;
  [[nodiscard]] psx::gte::ProjectedVertex vertex(int corner) const;
  void setVertex(int corner, const psx::gte::ProjectedVertex &vertex) const;
  // Links the packet into the bucket stage's OT bucket.
  void link(std::uint32_t orderingTable) const;

  // 0 average, 2 nearest, 1 and 3 farthest (the point-lit emitters).
  static ModelDepth litDepth(std::uint32_t flags);
  // 1 farthest, 2 nearest, anything else average; SOP compares the whole flag byte, the others its low 2 bits.
  static ModelDepth depthOf(std::uint32_t flags, std::uint32_t modeMask);
  // 0 average, 1 farthest, anything else nearest (the flagged overlay copy).
  static ModelDepth flaggedDepth(std::uint32_t flags);
  // `hideFlag` hides the record while the scratchpad word 0x1F80009C is set.
  static bool hidden(const psx::present::EmitMemory &memory, std::uint32_t flags, std::uint32_t hideFlag = kHideFlag);
  bool hiddenByX(const ModelXHide &rule) const;
  static bool hiddenByX(const psx::present::EmitMemory &memory,
                        const ModelXHide &rule,
                        const ModelShape &shape,
                        std::uint32_t record);

  // Packet offsets of each corner's colour and SXY; a corner's SY is its SX + 2.
  static constexpr std::array<std::uint32_t, 4> kColour{4u, 0x10u, 0x1Cu, 0x28u};
  static constexpr std::array<std::uint32_t, 4> kScreen{8u, 0x14u, 0x20u, 0x2Cu};
  // Packet offsets of each corner's UV.
  static constexpr std::array<std::uint32_t, 4> kUv{0xCu, 0x18u, 0x24u, 0x30u};

  // Corners 0..2 into the GTE for RTPT, and their projections into the packet.
  void loadTriangle() const;
  void storeTriangle() const;
  // Corner 3 into the GTE for RTPS.
  void loadCornerThree() const;
  // The screen cull over the packet's corners.
  bool onScreen(const psx::present::ScreenCull &visible) const;

private:
  bool transformFailed() const;
  bool facesAway() const;
  void storeDepth(ModelDepth mode, const std::array<std::int32_t, 4> &depths) const;

  psx::present::EmitMemory mMemory;
  const ModelShape &mShape;
  std::uint32_t mRecord;
  std::uint32_t mPacket;
  ModelStage mStage;
};

// A guest rsin/rcos call from an emitter body: the guest leaf from its call site.
struct EmitterTrigCall {
  bool cosine;
  std::uint32_t returnAddress;
};
std::int32_t emitterTrig(const psx::present::EmitMemory &memory, EmitterTrigCall call, std::int32_t angle);

// Runs `emit(packet)` for each record of the list in `call`, each the element of its list and index. `emit` returns
// whether it linked the packet, and the pool advances past it, or the next free packet address itself. Returns the
// address past the list. `finishGround(packet, piece)` finishes the part in view of a record a GTE error dropped
// (ClippedGround::drawDropped), for an `emit` that returns a bool.
template <typename Emit, typename FinishGround = std::nullptr_t>
std::uint32_t emitModelList(const psx::present::EmitMemory &memory,
                            const ListCall &call,
                            const ModelShape &shape,
                            ModelStage stage,
                            Emit emit,
                            FinishGround finishGround = nullptr) {
  std::uint32_t record = call.list;
  const PacketPool pool(memory);
  std::uint32_t packet = pool.cursor();
  for (std::uint32_t index = 0; index != call.count; ++index, record += shape.recordBytes) {
    const ModelPacket model(memory, shape, {.record = record, .packet = packet}, stage);
    if constexpr (std::is_same_v<std::invoke_result_t<Emit &, const ModelPacket &>, bool>) {
      if (emit(model)) {
        packet += shape.packetBytes;
      } else {
        static_assert(!std::is_same_v<FinishGround, std::nullptr_t>);
        ClippedGround::drawDropped(
            memory, call, record, shape.list == ModelList::Gt4, [&](ClippedGround::Piece &piece) {
              return finishGround(model, piece);
            });
      }
    } else {
      packet = emit(model);
    }
  }
  pool.setCursor(packet);
  return record;
}

} // namespace tomba::render

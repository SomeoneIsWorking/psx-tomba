// game/render/lit_model_emitter.cpp — the point-lit GT3/GT4 model emitters. See lit_model_emitter.h.
#include "lit_model_emitter.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "gte_registers.h"
#include "guest_abi.h"
#include "horizontal_visibility_cull.h"
#include "host_record.h"
#include "list_job.h"
#include "model_packet.h"
#include "trig.h"

#include <array>
#include <string_view>

namespace tomba::render {
namespace {

using psx::present::ScreenCull;

constexpr GuestFrameSpill kSpills[] = {{23, 0x34},
                                       {22, 0x30},
                                       {21, 0x2C},
                                       {20, 0x28},
                                       {31, 0x3C},
                                       {30, 0x38},
                                       {19, 0x24},
                                       {18, 0x20},
                                       {17, 0x1C},
                                       {16, 0x18}};
constexpr std::uint32_t kFrameBytes = 0x40u;
constexpr std::uint32_t kOtArgument = 0x44u;        // a1, spilled to the caller's argument area
constexpr std::uint32_t kIntensityArgument = 0x4Cu; // a3, likewise
constexpr std::uint32_t kSeedLocal = 0x10u;         // RGBC is loaded with this word's address, not the word
constexpr std::uint32_t kMaskLocal = 0x14u;         // GT4 only, once a record is drawn

constexpr std::uint32_t kGt3Seed = 0x34808080u;
constexpr std::uint32_t kGt4Seed = 0x3C808080u;

constexpr std::uint32_t kLight = 0x1F800160u; // s16 x, y, z
constexpr std::int32_t kMaxIntensity = 0x4000;
constexpr std::uint32_t kDeepenFlag = 8u;
constexpr std::int32_t kDeepenBias = 0x80;

// Twice the corner's distance to the light, capped.
std::int32_t lightIntensity(const psx::present::EmitMemory &memory, const std::array<std::int16_t, 3> &point) {
  const std::int32_t length = Trig::vecLen(point[0] - memory.mem_r16s(kLight + 0u),
                                           point[1] - memory.mem_r16s(kLight + 2u),
                                           point[2] - memory.mem_r16s(kLight + 4u));
  const std::int32_t intensity = length * 2;
  return intensity > kMaxIntensity ? kMaxIntensity : intensity;
}

template <typename Record>
void light(const psx::present::EmitMemory &memory,
           const ModelShape &shape,
           const Record &packet,
           std::uint32_t fixedIntensity) {
  std::array<std::int32_t, 4> intensity{};
  for (int corner = 0; corner < shape.cornerCount; ++corner) {
    intensity[corner] = fixedIntensity != 0u ? static_cast<std::int32_t>(fixedIntensity)
                                             : lightIntensity(memory, packet.modelPoint(corner));
  }
  for (int corner = 0; corner < shape.cornerCount; ++corner) {
    packet.shade({.corner = corner, .intensity = intensity[corner]});
  }
}

// Depth, bucket, last UV, light and link once the record is on screen; false when it is dropped.
// The list's OT and fixed intensity (a1, a3), as its arguments hold them.
struct ListArguments {
  std::uint32_t ot;
  std::uint32_t intensity;
};

template <typename Record>
bool finish(const psx::present::EmitMemory &memory,
            const ModelShape &shape,
            const Record &packet,
            LitModelEmitter::FlagBits bits,
            const ListArguments &arguments) {
  const std::uint32_t flags = packet.flags();
  const bool hidesBeforeStaging = shape.list == ModelList::Gt4;
  const bool hides = bits.hideFlag != 0u && ModelPacket::hidden(memory, flags, bits.hideFlag);
  if (hides && hidesBeforeStaging) {
    return false;
  }
  packet.stageDepths(kDepthStage);
  if (hides && !hidesBeforeStaging) {
    return false;
  }
  packet.depth(ModelPacket::litDepth(flags), kDepthStage);
  if (bits.deepen && (flags & kDeepenFlag) != 0u) {
    packet.biasBucket(kDeepenBias);
  }
  if (packet.bucket() < 0) {
    return false;
  }
  packet.storeLastUv();
  light(memory, shape, packet, arguments.intensity);
  packet.link(arguments.ot);
  return true;
}

// The guest call inside its frame.
void runGuest(Core &core, const ScreenCull &visible, LitModelEmitter::FlagBits bits, bool quad) {
  core.r[2] = LitModelEmitter::emit(core, ListCall::fromRegisters(core), visible, bits, quad);
}

template <std::uint32_t Entry, bool Quad, LitModelEmitter::FlagBits Bits> void emitAt(Core *core) {
  const ScreenCull visible = horizontal_cull::forDrawWindow(core);
  if constexpr (Quad) {
    LitModelEmitter::gt4(*core, visible, Bits);
  } else {
    LitModelEmitter::gt3(*core, visible, Bits);
  }
}

struct Copy {
  std::string_view image;
  std::uint32_t gt3;
  std::uint32_t gt4;
  psx::cpu::NativeFunction gt3Body;
  psx::cpu::NativeFunction gt4Body;
};

constexpr auto kRetail = LitModelEmitter::kRetailFlags;
constexpr auto kA01 = LitModelEmitter::kA01Flags;
constexpr auto kA06 = LitModelEmitter::kA06Flags;

constexpr Copy kCopies[] = {
    {"A01", 0x801316A8u, 0x80131BB0u, &emitAt<0x801316A8u, false, kA01>, &emitAt<0x80131BB0u, true, kA01>},
    {"A05", 0x8013544Cu, 0x8013590Cu, &emitAt<0x8013544Cu, false, kRetail>, &emitAt<0x8013590Cu, true, kRetail>},
    {"A06", 0x8013C0D8u, 0x8013C5B4u, &emitAt<0x8013C0D8u, false, kA06>, &emitAt<0x8013C5B4u, true, kA06>},
    {"A07", 0x8012CDF4u, 0x8012D2B4u, &emitAt<0x8012CDF4u, false, kRetail>, &emitAt<0x8012D2B4u, true, kRetail>},
    {"A08", 0x80129BACu, 0x8012A06Cu, &emitAt<0x80129BACu, false, kRetail>, &emitAt<0x8012A06Cu, true, kRetail>},
};

} // namespace

std::uint32_t LitModelEmitter::emit(
    const psx::present::EmitMemory &memory, const ListCall &call, const ScreenCull &visible, FlagBits bits, bool quad) {
  if (const std::optional<std::uint32_t> end =
          sessionOf(&memory.core()).playerModel.draw(memory, call, quad, [&](const HostRecord &record) {
            if (record.projectGt3(kColourMask, visible)) {
              finish(memory, kModelGt3, record, bits, {.ot = call.ot, .intensity = call.a3});
            }
          })) {
    return *end;
  }
  const std::uint32_t sp = call.sp;
  const ModelShape &shape = quad ? kModelGt4 : kModelGt3;
  memory.mem_w32(sp + kOtArgument, call.ot);
  memory.mem_w32(sp + kIntensityArgument, call.a3);
  memory.mem_w32(sp + kSeedLocal, quad ? kGt4Seed : kGt3Seed);
  memory.core().gte().writeData(psx::gte::kRgbc, sp + kSeedLocal);
  if (call.count != 0u && quad) {
    memory.mem_w32(sp + kMaskLocal, kColourMask);
  }
  return emitModelList(
      memory,
      call,
      shape,
      kOverlayStage,
      [&](const ModelPacket &packet) {
        const bool projected =
            quad
                ? packet.projectGt4({.firstColourMask = kColourCodeMask, .colourMask = kColourMask, .visible = visible})
                : packet.projectGt3(kColourMask, visible);
        return projected &&
               finish(memory,
                      shape,
                      packet,
                      bits,
                      {.ot = memory.mem_r32(sp + kOtArgument), .intensity = memory.mem_r32(sp + kIntensityArgument)});
      },
      [&](const ModelPacket & /*packet*/, ClippedGround::Piece &piece) {
        if (bits.hideFlag != 0u && ModelPacket::hidden(memory, piece.flags, bits.hideFlag)) {
          return false;
        }
        const std::uint32_t fixed = memory.mem_r32(sp + kIntensityArgument);
        for (ClipPoint &corner : piece.placed.polygon.points()) {
          const std::array<std::int16_t, 3> point{static_cast<std::int16_t>(corner.x),
                                                  static_cast<std::int16_t>(corner.y),
                                                  static_cast<std::int16_t>(corner.z)};
          ClippedGround::Piece::toFar(
              memory.core(), corner, fixed != 0u ? static_cast<std::int32_t>(fixed) : lightIntensity(memory, point));
        }
        if (bits.deepen && (piece.flags & kDeepenFlag) != 0u) {
          piece.bias = kDeepenBias;
        }
        return true;
      });
}

void LitModelEmitter::gt3(Core &core, const ScreenCull &visible, FlagBits flags) {
  GuestFrame<kFrameBytes, 10> frame(&core, kSpills);
  runGuest(core, visible, flags, false);
}

void LitModelEmitter::gt4(Core &core, const ScreenCull &visible, FlagBits flags) {
  GuestFrame<kFrameBytes, 10> frame(&core, kSpills);
  runGuest(core, visible, flags, true);
}

void LitModelEmitter::registerOverrides(native::NativeOverrideCatalog &natives) {
  for (const Copy &copy : kCopies) {
    natives.declareOverlay(copy.image, copy.gt3, "LitModelEmitter::gt3", copy.gt3Body);
    natives.declareOverlay(copy.image, copy.gt4, "LitModelEmitter::gt4", copy.gt4Body);
  }
}

} // namespace tomba::render

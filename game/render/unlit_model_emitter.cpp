// game/render/unlit_model_emitter.cpp — the unlit model emitters. See unlit_model_emitter.h.
#include "unlit_model_emitter.h"

#include "blend.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "horizontal_visibility_cull.h"
#include "host_record.h"
#include "projected_vertex.h"
#include "subdivided_ground.h"
#include "water_surface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <string_view>

namespace tomba::render {
namespace {

using psx::present::ScreenCull;

constexpr std::uint32_t kOtArgument = 4u; // a1's slot in the caller's argument area

ModelDepth depthOf(const UnlitModelEmitter::DepthRule &rule, std::uint32_t flags) {
  switch (rule.code) {
  case UnlitModelEmitter::ModeCode::ZeroAverage:
    return ModelPacket::flaggedDepth(flags);
  case UnlitModelEmitter::ModeCode::LowBits:
    return ModelPacket::litDepth(flags);
  case UnlitModelEmitter::ModeCode::Farthest:
    return ModelDepth::Farthest;
  case UnlitModelEmitter::ModeCode::OneFarTwoNear:
    break;
  }
  return ModelPacket::depthOf(flags, rule.modeMask);
}

std::uint32_t
scrollAmount(const psx::present::EmitMemory &memory, UnlitModelEmitter::ScrollRead read, std::uint32_t word) {
  if (word == 0u) {
    return 0u;
  }
  return read == UnlitModelEmitter::ScrollRead::Byte ? memory.mem_r8(word) : memory.mem_r16(word) >> 4;
}

template <typename Record>
void cue(const Record &packet, const ModelShape &shape, UnlitModelEmitter::Cue cue, std::uint32_t staged) {
  for (int corner = 0; corner < shape.cornerCount; ++corner) {
    switch (cue) {
    case UnlitModelEmitter::Cue::None:
      return;
    case UnlitModelEmitter::Cue::StagedDepth:
      packet.cueByDepth(corner, staged);
      break;
    case UnlitModelEmitter::Cue::Bucket:
      packet.cueByBucket(corner);
      break;
    case UnlitModelEmitter::Cue::FocusDistance:
      packet.cueByFocusDistance(corner);
      break;
    }
  }
}

template <typename Record>
void scrollUv(const psx::present::EmitMemory &memory, const Record &packet, const UnlitModelEmitter::UvScroll &scroll) {
  for (const UnlitModelEmitter::ScrollBit &bit : scroll.bits) {
    if ((packet.flags() & bit.flag) == 0u) {
      continue;
    }
    packet.scrollUv(scrollAmount(memory, scroll.read, bit.u), scrollAmount(memory, scroll.read, bit.v));
    if (bit.bucket != 0) {
      packet.setBucket(bit.bucket);
    }
    if (scroll.firstOnly) {
      return;
    }
  }
}

// A04's hides: flag bit 3 while the phase byte is 15 to 17, else bit 5 while 0x1F80009C is set.
bool hiddenByPhase(const psx::present::EmitMemory &memory, std::uint32_t flags) {
  constexpr std::uint32_t kPhaseFlag = 8u;
  constexpr std::uint32_t kHide = 0x20u;
  if ((flags & kPhaseFlag) != 0u) {
    const std::uint32_t phase = memory.mem_r8(0x1F800207u);
    return phase >= 15u && phase <= 17u;
  }
  return ModelPacket::hidden(memory, flags, kHide);
}

// rsin's 4.12 result to a screen-row offset.
constexpr std::int32_t kWaveShift = 10;

std::int32_t waveRows(const psx::present::EmitMemory &memory, std::uint32_t call, std::int32_t phase, std::int32_t x) {
  return emitterTrig(memory, {.cosine = false, .returnAddress = call}, phase + x * 4) >> kWaveShift;
}

// A replay places each corner's whole-row offset t of the way from the one the list read in the draw before.
template <typename Record>
void wave(const psx::present::EmitMemory &memory,
          const Record &packet,
          const ModelShape &shape,
          const UnlitModelEmitter::ScreenWave &rule,
          std::uint32_t list) {
  if (rule.flag == 0u || (packet.flags() & rule.flag) == 0u) {
    return;
  }
  const std::uint32_t phaseWord = memory.mem_r32(rule.phase);
  const auto phase = static_cast<std::int32_t>(phaseWord);
  DrawReplay &replay = sessionOf(&memory.core()).drawReplay;
  struct Blend {
    std::int32_t earlier;
    float t;
  };
  std::optional<Blend> blend;
  if (const std::optional<float> t = replay.frame().replaying()) {
    if (const std::optional<std::uint32_t> earlier = replay.wavePhases().earlier(list)) {
      blend = Blend{.earlier = static_cast<std::int32_t>(*earlier), .t = *t};
    }
  } else {
    replay.wavePhases().note(list, phaseWord);
  }
  for (int corner = 0; corner < shape.cornerCount; ++corner) {
    const auto index = static_cast<std::size_t>(corner);
    const std::int32_t x = packet.modelPoint(corner)[0];
    const std::uint32_t call = shape.cornerCount == 3 ? rule.gt3Calls[index] : rule.gt4Calls[index];
    const std::int32_t from = blend ? waveRows(memory, call, blend->earlier, x) : 0;
    const std::int32_t rows = waveRows(memory, call, phase, x);
    const psx::gte::ProjectedVertex vertex = packet.vertex(corner);
    const std::uint32_t word = vertex.word();
    const auto y = static_cast<std::uint16_t>((word >> 16) + static_cast<std::uint32_t>(rows));
    const psx::gte::ProjectedVertex stepped =
        vertex.steppedTo((word & 0xFFFFu) | (static_cast<std::uint32_t>(y) << 16));
    if (!blend) {
      packet.setVertex(corner, stepped);
      continue;
    }
    GtePlace place = vertex.place();
    place.y += static_cast<float>(psx::present::lerpExact(from, rows, blend->t));
    packet.setVertex(corner, {stepped.word(), place});
  }
  packet.biasBucket(rule.bucketBias);
}

// One record's steps after the list's entry; false when it is dropped.
struct RecordSteps {
  const UnlitModelEmitter::Variant &variant;
  const ScreenCull &visible;
  const ModelShape &shape;
  std::uint32_t frame; // the stack frame its depths stage in
  const ListCall &call;
  bool water; // better water draws the list's surface records (WaterSurface::drawsUnderSceneCamera)
};

template <typename Record>
bool emitRecord(const psx::present::EmitMemory &memory, const Record &packet, const RecordSteps &steps) {
  const auto &[variant, visible, shape, frame, call, water] = steps;
  if (packet.hiddenByX(variant.xHide)) {
    return false;
  }
  bool projected = false;
  if constexpr (Record::kTriangleOnly) {
    projected = packet.projectGt3(
        variant.colourMask, visible, variant.twoSidedFlag != 0u && (packet.flags() & variant.twoSidedFlag) != 0u);
  } else {
    if (shape.list == ModelList::Gt3) {
      projected = packet.projectGt3(
          variant.colourMask, visible, variant.twoSidedFlag != 0u && (packet.flags() & variant.twoSidedFlag) != 0u);
    } else if (variant.gt4CornerThreeFirst) {
      projected = packet.projectGt4CornerThreeFirst(variant.colourMask, visible);
    } else {
      projected = packet.projectGt4(
          {.firstColourMask = variant.firstGt4ColourMask, .colourMask = variant.colourMask, .visible = visible});
    }
  }
  if (!projected) {
    return false;
  }
  const UnlitModelEmitter::DepthRule &rule = variant.depth;
  const std::uint32_t flags = packet.flags() & rule.modeMask;
  if (variant.hideFlag != 0u && ModelPacket::hidden(memory, packet.flags(), variant.hideFlag)) {
    return false;
  }
  if (variant.phaseHides && hiddenByPhase(memory, packet.flags())) {
    return false;
  }
  const ModelDepth mode = depthOf(rule, flags);
  const bool perMode = rule.staging == UnlitModelEmitter::Staging::PerMode;
  const std::uint32_t staged =
      frame + (perMode && mode == ModelDepth::Nearest ? static_cast<std::uint32_t>(shape.cornerCount) * 4u : 0u);
  if (rule.staging == UnlitModelEmitter::Staging::Registers) {
    packet.depthFromRegisters(mode);
  } else {
    if (rule.staging == UnlitModelEmitter::Staging::Always || mode != ModelDepth::Average) {
      packet.stageDepths(staged);
    }
    packet.depth(mode, staged);
  }
  // A sorted GT4 drops whole, its host triangles with it.
  if (packet.sourceQuad() && rule.gt4DropsSorted && mode != ModelDepth::Average) {
    return false;
  }
  if (variant.dropsNearest && mode == ModelDepth::Nearest) {
    return false;
  }
  packet.clampNear(rule.nearClamp);
  const std::int32_t bucket = packet.bucket(rule.bandBias);
  if (bucket < 0) {
    return false;
  }
  if ((packet.flags() & variant.nearerFlag) != 0u) {
    if (bucket < UnlitModelEmitter::kNearerBuckets) {
      return false;
    }
    packet.setBucket(bucket - UnlitModelEmitter::kNearerBuckets);
  }
  cue(packet, shape, variant.cue, staged);
  packet.storeLastUv();
  scrollUv(memory, packet, variant.uvScroll);
  wave(memory, packet, shape, variant.wave, call.list);
  packet.link(call.ot);
  if constexpr (!Record::kTriangleOnly) {
    constexpr auto kUnlitModel = WaterSurface::Source::UnlitModel;
    if (water && WaterSurface::isSurface(memory, packet.record(), kUnlitModel)) {
      sessionOf(&memory.core())
          .waterSurface.draw(
              memory,
              {.record = packet.record(), .quad = packet.sourceQuad(), .packet = packet.packet(), .ot = call.ot},
              kUnlitModel);
    }
  }
  return true;
}

// The part in view of a ground record a GTE error dropped, finished as emitRecord finishes a record it draws. A replay
// places a wave's rows at the tick's own phase.
bool finishClipped(const psx::present::EmitMemory &memory,
                   const ModelPacket &packet,
                   const UnlitModelEmitter::Variant &variant,
                   ClippedGround::Piece &piece) {
  const std::uint32_t flags = piece.flags;
  if (packet.hiddenByX(variant.xHide) ||
      (variant.hideFlag != 0u && ModelPacket::hidden(memory, flags, variant.hideFlag)) ||
      (variant.phaseHides && hiddenByPhase(memory, flags))) {
    return false;
  }
  const ModelDepth mode = depthOf(variant.depth, flags & variant.depth.modeMask);
  if ((packet.sourceQuad() && variant.depth.gt4DropsSorted && mode != ModelDepth::Average) ||
      (variant.dropsNearest && mode == ModelDepth::Nearest)) {
    return false;
  }
  for (ClipPoint &corner : piece.placed.polygon.points()) {
    if (variant.cue == UnlitModelEmitter::Cue::StagedDepth) {
      ClippedGround::Piece::toFar(memory.core(), corner, ClippedGround::Piece::depth(corner) >> 2);
    } else if (variant.cue == UnlitModelEmitter::Cue::FocusDistance) {
      const std::array<std::int16_t, 3> point{static_cast<std::int16_t>(corner.x),
                                              static_cast<std::int16_t>(corner.y),
                                              static_cast<std::int16_t>(corner.z)};
      ClippedGround::Piece::toFar(memory.core(), corner, ModelPacket::focusIntensity(memory, point));
    }
  }
  const UnlitModelEmitter::UvScroll &scroll = variant.uvScroll;
  for (const UnlitModelEmitter::ScrollBit &bit : scroll.bits) {
    if ((flags & bit.flag) == 0u) {
      continue;
    }
    piece.scroll(scrollAmount(memory, scroll.read, bit.u), scrollAmount(memory, scroll.read, bit.v));
    if (bit.bucket != 0) {
      piece.bucket = static_cast<std::uint32_t>(bit.bucket);
    }
    if (scroll.firstOnly) {
      break;
    }
  }
  if (const UnlitModelEmitter::ScreenWave &rule = variant.wave; (flags & rule.flag) != 0u) {
    const auto phase = static_cast<std::int32_t>(memory.mem_r32(rule.phase));
    for (ClipPoint &corner : piece.placed.polygon.points()) {
      const std::int32_t angle = (phase + (static_cast<std::int32_t>(corner.x) * 4)) & 0xFFF;
      const double sine = 4096.0 * std::sin(angle * std::numbers::pi / 2048.0);
      piece.shift(corner, 0, static_cast<std::int32_t>(std::floor(sine)) >> kWaveShift);
    }
    piece.bias = rule.bucketBias;
  }
  return true;
}

// Every copy draws inside a replayed section, so it saves nothing.
template <std::uint32_t Entry, bool Quad, const UnlitModelEmitter::Variant &Data> void emitAt(Core *core) {
  const ListCall call = ListCall::fromRegisters(*core);
  core->r[2] = UnlitModelEmitter::emit(*core, call, horizontal_cull::forDrawWindow(core), Data, Quad);
}

struct Copy {
  std::string_view image; // empty for the resident executable
  std::uint32_t gt3;
  std::uint32_t gt4; // 0 when the copy has no GT4
  psx::cpu::NativeFunction gt3Body;
  psx::cpu::NativeFunction gt4Body;
};

constexpr const auto &kResident = UnlitModelEmitter::kResident;
constexpr const auto &kSop = UnlitModelEmitter::kSop;
constexpr const auto &kA01Cue = UnlitModelEmitter::kA01Cue;
constexpr const auto &kFlagged = UnlitModelEmitter::kFlagged;
constexpr const auto &kSopNear = UnlitModelEmitter::kSopNear;
constexpr const auto &kSopNearWide = UnlitModelEmitter::kSopNearWide;
constexpr const auto &kSopNearLifted = UnlitModelEmitter::kSopNearLifted;
constexpr const auto &kA06 = UnlitModelEmitter::kA06;
constexpr const auto &kA06Scroll = UnlitModelEmitter::kA06Scroll;
constexpr const auto &kA0eArena = UnlitModelEmitter::kA0eArena;
constexpr const auto &kA02 = UnlitModelEmitter::kA02;
constexpr const auto &kA0a = UnlitModelEmitter::kA0a;
constexpr const auto &kA0f = UnlitModelEmitter::kA0f;
constexpr const auto &kA0d = UnlitModelEmitter::kA0d;
constexpr const auto &kA03 = UnlitModelEmitter::kA03;
constexpr const auto &kA05Plain = UnlitModelEmitter::kA05Plain;
constexpr const auto &kA04ThawedGt3 = UnlitModelEmitter::kA04ThawedGt3;
constexpr const auto &kA04ThawedGt4 = UnlitModelEmitter::kA04ThawedGt4;
constexpr const auto &kA0kCue = UnlitModelEmitter::kA0kCue;
constexpr const auto &kA0kDistance = UnlitModelEmitter::kA0kDistance;

constexpr Copy kCopies[] = {
    {{}, 0x8007FDB0u, 0x8008007Cu, &emitAt<0x8007FDB0u, false, kResident>, &emitAt<0x8008007Cu, true, kResident>},
    {"SOP", 0x801099B4u, 0x80109C80u, &emitAt<0x801099B4u, false, kSop>, &emitAt<0x80109C80u, true, kSop>},
    {"A0B", 0x80112A24u, 0x80112CF0u, &emitAt<0x80112A24u, false, kSop>, &emitAt<0x80112CF0u, true, kSop>},
    {"A0C", 0x80113788u, 0x80113A54u, &emitAt<0x80113788u, false, kSop>, &emitAt<0x80113A54u, true, kSop>},
    {"A01", 0x80132690u, 0x801329C4u, &emitAt<0x80132690u, false, kA01Cue>, &emitAt<0x801329C4u, true, kA01Cue>},
    {"A0A", 0x801103F4u, 0x80110698u, &emitAt<0x801103F4u, false, kFlagged>, &emitAt<0x80110698u, true, kFlagged>},
    {"A0B", 0x80113150u, 0x801133F4u, &emitAt<0x80113150u, false, kFlagged>, &emitAt<0x801133F4u, true, kFlagged>},
    {"A0C", 0x80113EB4u, 0x80114158u, &emitAt<0x80113EB4u, false, kFlagged>, &emitAt<0x80114158u, true, kFlagged>},
    {"A0D", 0x80113748u, 0x801139ECu, &emitAt<0x80113748u, false, kFlagged>, &emitAt<0x801139ECu, true, kFlagged>},
    {"A0E", 0x80113AECu, 0x80113DE0u, &emitAt<0x80113AECu, false, kA0eArena>, &emitAt<0x80113DE0u, true, kA0eArena>},
    {"A0E", 0x80114458u, 0x801146FCu, &emitAt<0x80114458u, false, kFlagged>, &emitAt<0x801146FCu, true, kFlagged>},
    {"A0F", 0x801157CCu, 0x80115A70u, &emitAt<0x801157CCu, false, kFlagged>, &emitAt<0x80115A70u, true, kFlagged>},
    {"A0H", 0x8010B6BCu, 0x8010B960u, &emitAt<0x8010B6BCu, false, kFlagged>, &emitAt<0x8010B960u, true, kFlagged>},
    {"A0I", 0x8010BB40u, 0x8010BDE4u, &emitAt<0x8010BB40u, false, kFlagged>, &emitAt<0x8010BDE4u, true, kFlagged>},
    {"A0J", 0x8010AB20u, 0x8010ADC4u, &emitAt<0x8010AB20u, false, kFlagged>, &emitAt<0x8010ADC4u, true, kFlagged>},
    {"A0G", 0x8010BC40u, 0x8010BF28u, &emitAt<0x8010BC40u, false, kSopNear>, &emitAt<0x8010BF28u, true, kSopNear>},
    {"A0I", 0x8010B3DCu, 0x8010B6C4u, &emitAt<0x8010B3DCu, false, kSopNear>, &emitAt<0x8010B6C4u, true, kSopNear>},
    {"A0H",
     0x8010AF58u,
     0x8010B240u,
     &emitAt<0x8010AF58u, false, kSopNearWide>,
     &emitAt<0x8010B240u, true, kSopNearWide>},
    {"A06", 0x8013CF00u, 0x8013D1E4u, &emitAt<0x8013CF00u, false, kA06Scroll>, &emitAt<0x8013D1E4u, true, kA06Scroll>},
    {"A06", 0x8013BA44u, 0x8013BD40u, &emitAt<0x8013BA44u, false, kA06>, &emitAt<0x8013BD40u, true, kA06>},
    {"A0A", 0x8010F97Cu, 0x8010FD74u, &emitAt<0x8010F97Cu, false, kA0a>, &emitAt<0x8010FD74u, true, kA0a>},
    {"A0F", 0x80114A5Cu, 0x80114E70u, &emitAt<0x80114A5Cu, false, kA0f>, &emitAt<0x80114E70u, true, kA0f>},
    {"A0D", 0x80112DE4u, 0x801131B0u, &emitAt<0x80112DE4u, false, kA0d>, &emitAt<0x801131B0u, true, kA0d>},
    {"A04",
     0x801175FCu,
     0x801178A0u,
     &emitAt<0x801175FCu, false, kA04ThawedGt3>,
     &emitAt<0x801178A0u, true, kA04ThawedGt4>},
    {"A05", 0x8013484Cu, 0x80134B74u, &emitAt<0x8013484Cu, false, kA05Plain>, &emitAt<0x80134B74u, true, kA05Plain>},
    {"A03", 0x80110094u, 0u, &emitAt<0x80110094u, false, kA03>, nullptr},
    {"A02", 0x80124DB8u, 0x80125100u, &emitAt<0x80124DB8u, false, kA02>, &emitAt<0x80125100u, true, kA02>},
    {"A0J",
     0x8010A3ACu,
     0x8010A69Cu,
     &emitAt<0x8010A3ACu, false, kSopNearLifted>,
     &emitAt<0x8010A69Cu, true, kSopNearLifted>},
    {"A0K", 0x801163E0u, 0x80116708u, &emitAt<0x801163E0u, false, kA0kCue>, &emitAt<0x80116708u, true, kA0kCue>},
    {"A0K",
     0x80114F1Cu,
     0x8011562Cu,
     &emitAt<0x80114F1Cu, false, kA0kDistance>,
     &emitAt<0x8011562Cu, true, kA0kDistance>},
};

} // namespace

std::uint32_t UnlitModelEmitter::emit(const psx::present::EmitMemory &memory,
                                      const ListCall &call,
                                      const ScreenCull &visible,
                                      const Variant &variant,
                                      bool quad) {
  const ModelShape &shape = quad ? kModelGt4 : kModelGt3;
  const std::uint32_t frame = call.sp - (quad ? variant.gt4FrameBytes : variant.gt3FrameBytes);
  const RecordSteps steps{.variant = variant,
                          .visible = visible,
                          .shape = shape,
                          .frame = frame,
                          .call = call,
                          .water = WaterSurface::drawsUnderSceneCamera(memory)};
  if (const std::optional<std::uint32_t> end =
          sessionOf(&memory.core()).playerModel.draw(memory, call, quad, [&](const HostRecord &record) {
            emitRecord(memory, record, steps);
          })) {
    return *end;
  }
  if (quad && variant.gt4StoresOt) {
    memory.mem_w32(call.sp + kOtArgument, call.ot);
  }
  if (variant.clipsErrored) {
    return emitModelList(memory, call, shape, variant.stage, [&](const ModelPacket &packet) {
      if (emitRecord(memory, packet, steps)) {
        return packet.packet() + shape.packetBytes;
      }
      const bool errored = static_cast<std::int32_t>(memory.core().gte().readControl(psx::gte::kFlag)) < 0;
      return errored ? SubdividedGround::linkErroredTriangle(memory, packet, call.ot) : packet.packet();
    });
  }
  return emitModelList(
      memory,
      call,
      shape,
      variant.stage,
      [&](const ModelPacket &packet) {
        return emitRecord(memory, packet, steps);
      },
      [&](const ModelPacket &packet, ClippedGround::Piece &piece) {
        return finishClipped(memory, packet, variant, piece);
      });
}

void UnlitModelEmitter::gt3(Core &core, const ScreenCull &visible, const Variant &variant) {
  core.r[2] = emit(core, ListCall::fromRegisters(core), visible, variant, false);
}

void UnlitModelEmitter::gt4(Core &core, const ScreenCull &visible, const Variant &variant) {
  core.r[2] = emit(core, ListCall::fromRegisters(core), visible, variant, true);
}

void UnlitModelEmitter::registerOverrides(native::NativeOverrideCatalog &natives) {
  for (const Copy &copy : kCopies) {
    if (copy.image.empty()) {
      natives.declare(copy.gt3, "UnlitModelEmitter::gt3", copy.gt3Body);
      natives.declare(copy.gt4, "UnlitModelEmitter::gt4", copy.gt4Body);
    } else {
      natives.declareOverlay(copy.image, copy.gt3, "UnlitModelEmitter::gt3", copy.gt3Body);
      if (copy.gt4 != 0u) {
        natives.declareOverlay(copy.image, copy.gt4, "UnlitModelEmitter::gt4", copy.gt4Body);
      }
    }
  }
}

} // namespace tomba::render

// game/render/fx_sprite_anchored.cpp — FxSpriteAnchored. See fx_sprite_anchored.h.
// Extents [0x80027CB4, 0x800281EC), [0x800286CC, 0x800288AC), [0x8002DBE4, 0x8002DD88) and A01 [0x8012E868,
// 0x8012E974).
#include "fx_sprite_anchored.h"
#include "core/overrides/guest_jal.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "fx_sprite_publish.h"
#include "guest_abi.h"
#include "guest_ordering_table.h"
#include "list_job.h"
#include "packed_mesh.h"
#include "scaled_sprites.h"

#include <iterator>
#include <optional>

namespace tomba {

namespace {

constexpr uint32_t kDqaBase = 6; // MAC0 = n * DQA, so this is the base sprite size

// Node fields.
constexpr uint32_t kScaleByte = 0x06;     // u8 size multiplier, 4.4 fixed point
constexpr uint32_t kCueByte = 0x07;       // u8 depth cue, << 4 into IR0
constexpr uint32_t kWorldAnchorXY = 0x2C; // u32 packed world VX (lo16) | VY (hi16)
constexpr uint32_t kWorldAnchorZ = 0x30;  // u32 world VZ in the low half; the high half is kOtBias
constexpr uint32_t kOtBias = 0x32;        // s16 added to the OT bucket key
constexpr uint32_t kRecordHead = 0x34;    // u32 sprite-record list; 0x800286CC: u16 x and y scales
constexpr uint32_t kRecordTail = 0x38;    // u32 record the writer returns
constexpr uint32_t kScript = 0x3C;        // u32 0x800286CC frame script cursor
constexpr uint32_t kScriptNext = 0x40;    // u32 0x800286CC next script byte, 0 to hold the frame
constexpr uint32_t kTextureClut = 0x44;   // u32 the writer's a1: CLUT (lo16), texture page (hi16)
constexpr uint32_t kScalePair = 0x48;     // s16 x and y scales of 0x8002801C
constexpr uint32_t kFrameTable = 0x50;    // u32 0x800286CC frame lists

// Where an animated-quads emitter's node keeps its u16 x and y scales, frame script cursor, next script byte and frame
// lists: an effect node's, and those of an object A01's 0x8012E868 draws.
struct QuadFields {
  uint32_t scales;
  uint32_t script;
  uint32_t next;
  uint32_t table;
};
constexpr QuadFields kEffectQuads{.scales = kRecordHead, .script = kScript, .next = kScriptNext, .table = kFrameTable};
constexpr QuadFields kObjectQuads{.scales = 0x60, .script = 0x64, .next = 0x68, .table = 0x6C};
constexpr uint32_t kObjectX = 0x2E; // s16 world place of an object
constexpr uint32_t kObjectY = 0x32;
constexpr uint32_t kObjectZ = 0x36;

constexpr uint32_t kHoldFrame = 0x80u;
constexpr int32_t kScaleByteShift = 4;
constexpr int32_t kScalePairShift = 8;

constexpr uint32_t kListTailResolve = 0x80031780u;

// 24-byte frame spilling s0 and ra; 0x800286CC spills ra only.
constexpr GuestFrameSpill kSpills[2] = {
    {16, 16},
    {31 /*ra*/, 20},
};
constexpr GuestFrameSpill kQuadSpills[1] = {{31 /*ra*/, 16}};
constexpr GuestFrameSpill kObjectSpills[6] = {{19, 36}, {20, 40}, {17, 28}, {31 /*ra*/, 44}, {18, 32}, {16, 24}};

uint32_t emitterOf(FxSpriteAnchored::Variant variant) {
  return FxSpriteAnchored::kEmitters[static_cast<uint32_t>(variant)];
}

struct AnchoredNode {
  psx::present::EmitMemory mMemory;
  uint32_t mBase;

  uint32_t recordHead() const {
    return mMemory.mem_r32(mBase + kRecordHead);
  }
  struct ScriptStep {
    uint32_t frame;
    uint32_t next;
  };
  // The frame at the script `cursor`, and the byte after it.
  ScriptStep scriptStep(uint32_t cursor) const {
    const uint32_t step = mMemory.mem_r8(cursor);
    if ((step & kHoldFrame) != 0u) {
      return {step & ~kHoldFrame, 0};
    }
    return {step, cursor + 1u};
  }
  FxSpritePublish::ProjectAnchorArgs anchor() const {
    return {.worldXY = mMemory.mem_r32(mBase + kWorldAnchorXY),
            .worldZ = mMemory.mem_r32(mBase + kWorldAnchorZ),
            .otBias = mMemory.mem_r16s(mBase + kOtBias)};
  }
  FxSpritePublish::ProjectAnchorArgs objectAnchor() const {
    return {.worldXY = mMemory.mem_r16(mBase + kObjectX) | (uint32_t(mMemory.mem_r16(mBase + kObjectY)) << 16),
            .worldZ = mMemory.mem_r16(mBase + kObjectZ),
            .otBias = 0};
  }
};

// The emitter as the guest calls it, handing a culled node to `resolveReturn`.
void drawForGuest(Core *c, FxSpriteAnchored::Variant variant, uint32_t node, uint32_t resolveReturn) {
  const render::ListCall call{.list = node,
                              .ot = c->mem_r32(render::OrderingTable::kBasePointer),
                              .count = 0,
                              .a3 = 0,
                              .sp = c->r[29],
                              .a1 = 0};
  FxSpriteAnchored::Drawn drawn = FxSpriteAnchored::Drawn::Nothing;
  {
    drawn = FxSpriteAnchored::draw(*c, variant, call);
  }
  if (drawn == FxSpriteAnchored::Drawn::Culled && resolveReturn != 0) {
    c->r[4] = node;
    tomba::guest::dispatchJalToReturn(*c, {.target = kListTailResolve, .returnAddress = resolveReturn});
  }
}

// Emitters whose frame spills s0 and ra, with the node in s0 for the callees to spill.
template <FxSpriteAnchored::Variant Variant, uint32_t ResolveReturn> void nodeInS0(Core *c) {
  GuestFrame<24, 2> frame(c, kSpills);
  GuestReg<16> nodeReg(c);
  nodeReg = c->r[4];
  drawForGuest(c, Variant, c->r[16], ResolveReturn);
}

void animatedQuads(Core *c) {
  GuestFrame<24, 1> frame(c, kQuadSpills);
  drawForGuest(c, FxSpriteAnchored::Variant::AnimatedQuads, c->r[4], 0);
}

void objectQuads(Core *c) {
  GuestFrame<48, 6> frame(c, kObjectSpills);
  drawForGuest(c, FxSpriteAnchored::Variant::ObjectQuads, c->r[4], 0);
}

} // namespace

FxSpriteAnchored::Drawn
FxSpriteAnchored::draw(const psx::present::EmitMemory &memory, Variant variant, const render::ListCall &call) {
  const AnchoredNode node{memory, call.list};
  const FxSpritePublish publish{memory};
  Core *core = &memory.core();
  uint32_t frame = 0;
  const bool ofObject = variant == Variant::ObjectQuads;
  const QuadFields &quads = ofObject ? kObjectQuads : kEffectQuads;
  if (variant == Variant::AnimatedQuads || ofObject) {
    const uint32_t cursor = memory.mem_r32(call.list + quads.script);
    if (cursor == 0) {
      return Drawn::Nothing;
    }
    const AnchoredNode::ScriptStep step = node.scriptStep(cursor);
    memory.mem_w32(call.list + quads.next, step.next);
    frame = step.frame;
  } else if (node.recordHead() == 0) {
    return Drawn::Nothing;
  }
  publish.loadSceneCamera(kDqaBase);
  if (!publish.projectAnchor(ofObject ? node.objectAnchor() : node.anchor())) {
    return Drawn::Culled;
  }
  const int32_t scale = publish.scaleX();
  switch (variant) {
  case Variant::Uniform:
    publish.setDepthCue(fxpublish::kDepthCueOff);
    publish.setScaleY(scale);
    break;
  case Variant::ByteScale: {
    // mult leaves hi/lo guest-visible; only LO is shifted.
    const auto product =
        (int32_t)(uint32_t)psx::cpu::multiply(core, scale, (int32_t)memory.mem_r8(call.list + kScaleByte));
    publish.setDepthCue(fxpublish::kDepthCueOff);
    publish.setScaleX(product >> kScaleByteShift);
    publish.setScaleY(product >> kScaleByteShift);
    break;
  }
  case Variant::ScalePair: {
    const auto y =
        (int32_t)psx::cpu::multiply(core, scale >> kScalePairShift, memory.mem_r16s(call.list + kScalePair + 2));
    const auto x = (int32_t)psx::cpu::multiply(core, scale >> kScalePairShift, memory.mem_r16s(call.list + kScalePair));
    publish.setDepthCue(fxpublish::kDepthCueOff);
    publish.setScaleY(y);
    publish.setScaleX(x);
    break;
  }
  case Variant::Cued:
    publish.setScaleY(scale);
    publish.setDepthCue((int32_t)(memory.mem_r8(call.list + kCueByte) << 4));
    break;
  case Variant::AnimatedQuads:
  case Variant::ObjectQuads: {
    const uint32_t records = memory.mem_r32(memory.mem_r32(call.list + quads.table) + (frame * 4u));
    const uint32_t scales = memory.mem_r32(call.list + quads.scales);
    render::BetterFire *fire = ModSettings::betterFire() ? &sessionOf(core).betterFire : nullptr;
    const std::optional<render::BetterFire::Flame> flame =
        fire != nullptr ? fire->flame(memory, call.list, records, scales) : std::nullopt;
    const int32_t height = flame ? flame->yScale : (int32_t)(scales >> 16);
    const int32_t width = flame ? flame->xScale : (int32_t)(scales & 0xFFFFu);
    const auto y = (uint32_t)psx::cpu::multiply(core, scale, height);
    const auto x = (uint32_t)psx::cpu::multiply(core, scale, width);
    publish.setDepthCue(fxpublish::kDepthCueOff);
    publish.setScaleY((int32_t)(y >> kScalePairShift));
    publish.setScaleX((int32_t)(x >> kScalePairShift));
    const uint32_t packet = render::PacketPool(memory).cursor();
    render::PackedMesh::emitScreen(memory, {.list = records, .clutRows = 0, .ot = call.ot});
    if (flame) {
      fire->dress(memory, *flame, packet, call.ot);
    }
    return Drawn::Stamped;
  }
  }
  const uint32_t tail = render::ScaledSprites::stamp(memory,
                                                     {.records = node.recordHead(),
                                                      .textureClut = memory.mem_r32(call.list + kTextureClut),
                                                      .ot = call.ot,
                                                      .owner = call.list});
  memory.mem_w32(call.list + kRecordTail, tail);
  return Drawn::Stamped;
}

void FxSpriteAnchored::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kEmitters[0], "FxSpriteAnchored::uniform", &nodeInS0<Variant::Uniform, 0x80027E20u>);
  natives.declare(kEmitters[1], "FxSpriteAnchored::byteScale", &nodeInS0<Variant::ByteScale, 0x80027FC8u>);
  natives.declare(kEmitters[2], "FxSpriteAnchored::scalePair", &nodeInS0<Variant::ScalePair, 0x80028188u>);
  natives.declare(kEmitters[3], "FxSpriteAnchored::cued", &nodeInS0<Variant::Cued, 0u>);
  natives.declare(kEmitters[4], "FxSpriteAnchored::animatedQuads", &animatedQuads);
  natives.declareOverlay(
      "A01", kEmitters[5], "FxSpriteAnchored::objectQuads", &objectQuads, psx::cpu::NativeReturn::Void);
}

} // namespace tomba

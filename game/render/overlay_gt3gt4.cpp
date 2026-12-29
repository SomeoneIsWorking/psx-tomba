// game/render/overlay_gt3gt4.cpp — native mirror of the A00-overlay GT3/GT4 packet-emitter
// cluster: the RE trace and the byte-exact transcription.
//
// RE: Ghidra headless decompile of a live seaside-field RAM dump (scratch/decomp/render146.c,
// FUN_80146478 / FUN_801465ec / FUN_801467bc) cross-checked against the recorded binary evidence's
// register-accurate translation (authenticated executable/overlay evidence overlay guest 0x80146478/801465EC,
// authenticated executable/overlay evidence overlay guest 0x801467BC — the recorded guest instruction listing is a
// strict per- instruction transcription so it is the more precise source for GTE register indices/opcodes, which
// Ghidra's COP2 decompilation garbles into placeholder immediates).
//
// FUN_80146478(rec_header, ot_base): uVar2 = *rec_header (low16 = GT3 count, high16 = GT4 count);
//   gt3(rec_header+16, ot_base, uVar2&0xffff) -> returns the GT4 array base; gt4(that, ot_base,
//   uVar2>>16). Owned natively as OverlayGt3Gt4::submitBlock since 2026-07-29 — it was left on the
//   substrate when the two leaves were ported and was, at 127,275 hits per 6000 replay frames, the
//   busiest remaining typed runtime address dispatch target in the game. Wiring the leaves directly (rather than only
//   through this dispatcher) is still what covers the OTHER call site: a duplicate tail-shared copy
//   of the same call sequence the recorded binary evidence folded into FUN_80147FC4.
//
// Both leaves emit POLY_GT3 / POLY_GT4 via the GTE (RTPT + NCLIP + AVSZ3/a custom near-clamped Z
// blend) into the shared packet-pool bump allocator + OT linked list. Every GTE op and guest write
// below is required.
#include "overlay_gt3gt4.h"
#include "clipped_ground.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "game.h"
#include "guest_call.h"
#include "guest_ordering_table.h"
#include "horizontal_visibility_cull.h"
#include "list_job.h"
#include "model_packet.h"
#include "water_surface.h"
#include <array>
#include <cstddef>
#include <lucent/log.h>
#include <optional>
#include <stdio.h>
#include <string_view>
#include <utility>

#define COL_MASK                                                                                                       \
  0xFFF0F0F0u // low-nibble-per-byte clear on RGB889 words (matches the GPU;
              // same constant as game/render/submit.cpp)

namespace tomba {

// Both leaves' OT bucket, or kNoBucket outside the exclusive (4, 0x7FF); a dropped record's
// packet-pool writes are orphaned, as in the guest.
static int32_t overlay_gt_otz_index(const tomba::render::FarGround &farGround, int32_t z) {
  using tomba::render::OrderingTable;
  const int32_t idx = farGround.bucketOf(z);
  return OrderingTable::inDepthRangeExclusive(idx) ? idx : OrderingTable::kNoBucket;
}

// The flag-byte bit that marks a record's texture as scrolling, and the packet UV halfwords the scroll
// moves. The GT3 copy adds the offset to uv0 twice and never to uv2.
static constexpr uint32_t kScrollFlag = 4u;
static constexpr uint32_t kGt3ScrolledUv[] = {12u, 24u, 12u};
static constexpr uint32_t kGt4ScrolledUv[] = {12u, 24u, 36u, 48u};

// A packet and the guest halfword holding its UV scroll offset.
struct ScrolledPacket {
  uint32_t pool;
  uint32_t uvScroll;
};

// `add(halfword, offset)` for each scrolled UV halfword.
template <std::size_t N, typename Add>
static void
scrollUv(const psx::present::EmitMemory &memory, uint32_t uvScroll, const uint32_t (&halfwords)[N], Add add) {
  const int16_t offset = static_cast<int16_t>(memory.mem_r16(uvScroll));
  for (const uint32_t halfword : halfwords) {
    add(halfword, offset);
  }
}

template <std::size_t N>
static void
scrollUv(const psx::present::EmitMemory &memory, const ScrolledPacket &packet, const uint32_t (&halfwords)[N]) {
  const auto [pool, uvScroll] = packet;
  scrollUv(memory, uvScroll, halfwords, [&](uint32_t halfword, int16_t offset) {
    memory.mem_w16(pool + halfword,
                   static_cast<uint16_t>(static_cast<int16_t>(memory.mem_r16(pool + halfword)) + offset));
  });
}

// A linked record's packet drawn as better water when it is a surface (WaterSurface, A08's water).
static void drawWater(const psx::present::EmitMemory &memory, const tomba::render::WaterSurface::Draw &draw) {
  constexpr auto kFieldObject = tomba::render::WaterSurface::Source::FieldObject;
  if (tomba::render::WaterSurface::isSurface(memory, draw.record, kFieldObject)) {
    sessionOf(&memory.core()).waterSurface.draw(memory, draw, kFieldObject);
  }
}

// ---------------------------------------------------------------------------------------------
// FUN_80146478 — the FIELD SUBMIT BLOCK dispatcher.
//
// A submit block is a 16-byte header followed by a run of GT3 records (36 bytes each) and then a
// run of GT4 records (52 bytes each), packed back to back. Only the header's first word is read
// here: it carries BOTH run lengths, GT3 in the low half and GT4 in the high half. The GT3 leaf
// returns the address one past the last record it consumed — which is exactly where the GT4 run
// begins — so the two calls chain through v0 with no second length computed anywhere.
//
// This is the single busiest substrate-dispatch target in the game: a recdep-all histogram over
// 6000 frames of the retired recording seesaw-weight counted 127,275 hits, 4x the runner-up, i.e. ~21
// per frame (one per submit block the field walker hands over). Both of its leaves have been
// natively owned since 2026-07-08; this wrapper was the last substrate hop between the walker and
// them.
//
// FAITHFUL SUBSTRATE MIRROR, like its leaves — it runs on both SBS cores and its guest writes (the
// 32-byte stack frame below) are part of the byte-exact state, so the frame is MIRRORED rather than
// elided: sp descends 32, s1/ra/s0 spill at +20/+24/+16 in that program order, and the two guest
// return-address constants are live in ra across the calls. Contract confirmed by
// `binary ABI evidence 0x80146478 --contract` (frame_size 32, 3 spills, 2 direct call sites), not by hand.
//
// The two leaves are reached through their GENERATED A00 overlay guest entries wrappers, not by calling
// OverlayGt3Gt4::gt3/gt4 directly, even though on this leg the table resolves to exactly those two
// natives. Calling them directly measurably works and is one indirection cheaper — but it bypasses
// the registry's per-address hit counters, and `PSXPORT_DEBUG=ovhit` then reports the two busiest
// render leaves in the game as "NEVER HIT (registered but unreached)". That is an instrument telling
// a plain lie about live code, and the whole point of overrides::coverage() is that unreached-vs-
// unhooked has to stay distinguishable. Keep the dispatch decision in the one place that counts it.
namespace {

// The ground record a GTE error just dropped, its texture scrolled as the leaves scroll it (A08's walker).
void drawClipped(const psx::present::EmitMemory &memory,
                 const tomba::render::ListCall &call,
                 uint32_t uvScrollWord,
                 uint32_t rec,
                 bool quad) {
  using tomba::render::ClippedGround;
  ClippedGround::drawDropped(memory, call, rec, quad, [&](ClippedGround::Piece &piece) {
    if (uvScrollWord != OverlayGt3Gt4::kNoScroll && (piece.flags & kScrollFlag) != 0) {
      piece.scroll(memory.mem_r8(uvScrollWord), memory.mem_r8(uvScrollWord + 1u));
    }
    return true;
  });
}

constexpr uint32_t kFrameSize = 32;
constexpr uint32_t kSpillS0 = 16; // sp-relative, per the extracted contract
constexpr uint32_t kSpillS1 = 20;
constexpr uint32_t kSpillRa = 24;
constexpr uint32_t kBlockCounts = 0;          // low16 = GT3 record count, high16 = GT4 count
constexpr uint32_t kBlockRecords = 16;        // the records start past the 16-byte header
constexpr uint32_t kRaAfterGt3 = 0x8014649Cu; // guest return addresses, live in ra across each
constexpr uint32_t kRaAfterGt4 = 0x801464ACu; // call — not magic numbers, they are the RE'd PCs
} // namespace

void OverlayGt3Gt4::submitBlock(Core *c) {
  const uint32_t block = c->r[4];
  const uint32_t otBase = c->r[5];

  const uint32_t sp = c->r[29] - kFrameSize;
  c->r[29] = sp;
  c->mem_w32(sp + kSpillS1, c->r[17]);
  c->mem_w32(sp + kSpillRa, c->r[31]);
  c->mem_w32(sp + kSpillS0, c->r[16]);

  const uint32_t counts = c->mem_r32(block + kBlockCounts);
  c->r[16] = counts; // s0 — the packed pair, live across both calls
  c->r[17] = otBase; // s1 — the OT base, restored into a1 for the second call

  c->r[4] = block + kBlockRecords;
  c->r[5] = otBase;
  c->r[6] = counts & 0xFFFFu;
  c->r[31] = kRaAfterGt3;
  psx::cpu::callGuestNow(*c, __func__, 0x801465ECu);

  c->r[4] = c->r[2]; // the GT4 run begins where the GT3 run ended
  c->r[5] = c->r[17];
  c->r[6] = counts >> 16;
  c->r[31] = kRaAfterGt4;
  psx::cpu::callGuestNow(*c, __func__, 0x801467BCu); // its v0 falls through as this function's return value

  c->r[31] = c->mem_r32(sp + kSpillRa);
  c->r[17] = c->mem_r32(sp + kSpillS1);
  c->r[16] = c->mem_r32(sp + kSpillS0);
  c->r[29] = sp + kFrameSize;
}

// The GT3 leaf's gates after its RTPT, over the guest's GTE or a host triangle: FLAG, the frustum, the back face, the
// depth its flag byte picks and the bucket.
template <typename Triangle>
OverlayGt3Gt4::Emitted OverlayGt3Gt4::gt3Gates(const Triangle &triangle,
                                               uint32_t flagbyte,
                                               const psx::present::ScreenCull &visible,
                                               const tomba::render::FarGround &farGround) {
  if (triangle.failed()) {
    return {}; // GTE FLAG error -> drop this record
  }
  const std::array<psx::gte::ProjectedVertex, 3> screen = triangle.screen();
  const auto sxy0 = static_cast<int32_t>(screen[0].word()), sxy1 = static_cast<int32_t>(screen[1].word()),
             sxy2 = static_cast<int32_t>(screen[2].word());

  // Frustum reject, the recovered predicate: unsigned-compare the packed SXY words against the
  // frame HEIGHT, then (after <<16 each) against the draw WIDTH — an OR over corners on each axis,
  // the two axes AND-ed. The guest instruction path's own screen-bound test, at 0x8003B438 for the
  // quad form.
  //
  // WHAT CHANGED. The horizontal bound was a literal 320. A scan of all 29 authenticated images
  // found 70 structurally distinct culling owners and NOT ONE derives its bound from the guest's
  // own draw environment, so a
  // literal is narrow by construction the moment the frustum is widened, and this site was dropping
  // the ground in the new right band. The bound now comes from the window the port draws into; at
  // 4:3 that is 320 and the decision is bit-identical to the literal it replaces.
  //
  // The vertical bound STAYS kGuestFrameHeight, and that is a fact about the projection rather than
  // a leftover: the publication is guest 0x800509B4, which sets OFX/OFY = 160/120 and H = 350, and
  // widening OFX at unchanged OFY and H leaves the vertical field of view alone. The frame is 2*OFY
  // tall at every canvas width, so 240 is the height and only the width moves.
  const std::uint32_t height16 = static_cast<std::uint32_t>(tomba::horizontal_cull::kGuestFrameHeight) << 16;
  if (!((static_cast<std::uint32_t>(sxy0) < height16) || (static_cast<std::uint32_t>(sxy1) < height16) ||
        (static_cast<std::uint32_t>(sxy2) < height16))) {
    return {};
  }
  const std::uint32_t xs[3] = {static_cast<std::uint32_t>(sxy0) << 16,
                               static_cast<std::uint32_t>(sxy1) << 16,
                               static_cast<std::uint32_t>(sxy2) << 16};
  if (!visible.keepsX(xs, 3, psx::present::CornerDomain::Fixed16_16)) {
    return {};
  }
  if (triangle.facesAway()) {
    return {.facedAway = true}; // backface cull
  }
  int32_t z;
  if (flagbyte == 0) {
    z = triangle.averageDepth(); // AVSZ3 (straight OTZ average)
  } else {
    // flag bit 1 picks the nearest SZ (additive blend), else the farthest.
    z = tomba::render::OrderingTable::extremeDepth((flagbyte & 2u) == 0, triangle.depths());
  }
  const int32_t idx = overlay_gt_otz_index(farGround, z);
  if (idx < 0) {
    return {};
  }
  return {.bucket = static_cast<uint32_t>(idx)};
}

// The GTE after the GT3 leaf's RTPT, read as the leaf reads it.
struct GuestTriangle {
  Core *c;
  bool failed() const {
    return static_cast<int32_t>(c->gte().readControl(31)) < 0;
  }
  std::array<psx::gte::ProjectedVertex, 3> screen() const {
    return {c->gte().projected(0), c->gte().projected(1), c->gte().projected(2)};
  }
  bool facesAway() const {
    c->gte().execute(0x4B400006u); // NCLIP (backface / MAC0)
    return static_cast<int32_t>(c->gte().readData(24)) <= 0;
  }
  int32_t averageDepth() const {
    c->gte().execute(0x4B58002Du); // AVSZ3
    return static_cast<int32_t>(c->gte().readData(7));
  }
  std::array<int32_t, 3> depths() const {
    return {static_cast<int32_t>(c->gte().readData(17)),
            static_cast<int32_t>(c->gte().readData(18)),
            static_cast<int32_t>(c->gte().readData(19))};
  }
};

// FUN_801465EC — POLY_GT3 (gouraud-textured triangle) emit, GTE-driven, guest-writing.
// Record = 36 bytes: {+0 rgb0|code, +4 rgb1(rgb2=rgb1<<4)|flag@[31:24], +8 uv0|clut, +12 uv1|tpage,
//   +16 VXY0, +20 VZ0(lo)|VZ1(hi), +24 VXY1, +28 VXY2, +32 VZ2(lo)|uv2hi(hi)}.
// Output POLY_GT3 packet = 40 bytes (10 words): {+0 OT tag(len=9<<24|next), +4 rgb0|code RAW
//   (unmasked — a real asymmetry vs the GT4 leaf below and vs submit.cpp's own GT3, verified by
//   the guest instruction path: this record's colour0 word never passes through COL_MASK), +8 SXY0,
//   +12 uv0|clut, +16 rgb1&MASK, +20 SXY1, +24 uv1|tpage, +28 rgb2&MASK, +32 SXY2, +36 uv2hi}.
OverlayGt3Gt4::Emitted OverlayGt3Gt4::gt3Record(const psx::present::EmitMemory &memory,
                                                const RecordCall &record,
                                                const psx::present::ScreenCull &visible) {
  Core *const c = &memory.core();
  const uint32_t rec = record.rec;
  const uint32_t pool = record.pool;
  const uint32_t uvScroll = record.uvScroll;
  c->gte().writeData(0, memory.mem_r32(rec + 16)); // VXY0
  uint32_t vz01 = memory.mem_r32(rec + 20);
  c->gte().writeData(2, memory.mem_r32(rec + 24)); // VXY1
  c->gte().writeData(1, vz01);                     // VZ0
  c->gte().writeData(4, memory.mem_r32(rec + 28)); // VXY2
  uint32_t vz23 = memory.mem_r32(rec + 32);
  c->gte().writeData(3, vz01 >> 16); // VZ1
  c->gte().writeData(5, vz23);       // VZ2
  c->gte().execute(0x4A280030u);     // RTPT (triple perspective transform)

  uint32_t rgb1_src = memory.mem_r32(rec + 4);
  const uint32_t flagbyte = rgb1_src >> 24;
  const Emitted gated = gt3Gates(GuestTriangle{c}, flagbyte, visible, sessionOf(c).farGround);
  if (!gated.bucket) {
    return gated;
  }
  const std::array<psx::gte::ProjectedVertex, 3> screen{
      c->gte().projected(0), c->gte().projected(1), c->gte().projected(2)};

  // The packet, written only for a record every gate kept.
  const std::array words{memory.mem_r32(rec + 0), // rgb0|code, unmasked
                         screen[0].word(),
                         memory.mem_r32(rec + 8),
                         rgb1_src & COL_MASK,
                         screen[1].word(),
                         memory.mem_r32(rec + 12),
                         (rgb1_src << 4) & COL_MASK,
                         screen[2].word(),
                         vz23 >> 16}; // uv2hi
  const std::array<psx::present::EmitMemory::WordVertex, 3> vertices{{{1, screen[0]}, {4, screen[1]}, {7, screen[2]}}};
  memory.storeWords(pool + 4, words, vertices);
  if (uvScroll != kNoScroll && (flagbyte & kScrollFlag) != 0) {
    scrollUv(memory, {.pool = pool, .uvScroll = uvScroll}, kGt3ScrolledUv);
  }
  return gated;
}

uint32_t OverlayGt3Gt4::emitGt3(const psx::present::EmitMemory &memory,
                                const tomba::render::ListCall &call,
                                const Leaf &leaf,
                                const psx::present::ScreenCull &visible) {
  const auto host = [&](const tomba::render::HostRecord &record) {
    const Emitted gated = gt3Gates(record, record.flags(), visible, sessionOf(&memory.core()).farGround);
    if (!gated.bucket) {
      return;
    }
    if (leaf.uvScroll != kNoScroll && (record.flags() & kScrollFlag) != 0) {
      scrollUv(memory, leaf.uvScroll, kGt3ScrolledUv, [&](uint32_t halfword, int16_t offset) {
        record.addUvHalfword(halfword, offset);
      });
    }
    record.setBucket(static_cast<int32_t>(*gated.bucket));
    record.link(call.ot);
  };
  if (const std::optional<uint32_t> end = sessionOf(&memory.core()).playerModel.draw(memory, call, false, host)) {
    return *end;
  }
  const uint32_t uvScroll = leaf.uvScroll;
  uint32_t rec = call.list;
  tomba::render::OpenParts &openParts = eng(&memory.core()).openParts;
  openParts.hold({.shape = &tomba::render::kModelGt3, .list = call.list, .count = call.count});
  if (call.count == 0) {
    return rec;
  }
  const tomba::render::PacketPool packets(memory);
  const bool water = tomba::render::WaterSurface::drawsUnderSceneCamera(memory);
  uint32_t pool = packets.cursor();
  for (uint32_t count = call.count; count != 0; count--, rec += tomba::render::kModelGt3.recordBytes) {
    packets.reserve(pool, tomba::render::kModelGt3.packetBytes);
    const RecordCall record{.rec = rec, .pool = pool, .uvScroll = uvScroll};
    const Emitted emitted = gt3Record(memory, record, visible);
    if (emitted.bucket) {
      tomba::render::OrderingTable(memory, call.ot).link({.packet = pool, .words = 9u, .bucket = *emitted.bucket});
      if (water) {
        drawWater(memory, {.record = rec, .quad = false, .packet = pool, .ot = call.ot});
      }
      pool += tomba::render::kModelGt3.packetBytes;
    } else if (emitted.facedAway && !sessionOf(&memory.core()).farGround.drawing()) {
      openParts.holdDropped();
    } else {
      drawClipped(memory, call, uvScroll, rec, false);
    }
  }
  packets.setCursor(pool);
  return rec;
}

// FUN_801467BC — POLY_GT4 (gouraud-textured quad) emit, GTE-driven, guest-writing.
// Record = 44 bytes: {+0 rgb0|code, +4 rgb2(rgb3=rgb2<<4)|flag@[31:24], +8 uv0|clut, +12 uv1|tpage,
//   +16 uv2(lo)|uv3(hi), +20 VXY0, +24 VZ0(lo)|VZ1(hi), +28 VXY1, +32 VXY2, +36 VZ2(lo)|VZ3(hi),
//   +40 VXY3}. VXY3/VZ3 are transformed by a separate RTPS (the GTE's RTPT only handles 3 points).
// Output POLY_GT4 packet = 52 bytes (13 words): {+0 tag(len=0xC<<24|next), +4 rgb0&MASK, +8 SXY0,
//   +12 uv0|clut, +16 rgb1&MASK, +20 SXY1, +24 uv1|tpage, +28 rgb2&MASK, +32 SXY2, +36 uv2,
//   +40 rgb3&MASK, +44 SXY3, +48 uv3}. Unlike the GT3 leaf above, rgb0 here IS masked — verified
// against the guest instruction path, not "fixed" to match GT3 (the asymmetry is faithful, not a bug).
OverlayGt3Gt4::Emitted OverlayGt3Gt4::gt4Record(const psx::present::EmitMemory &memory, const RecordCall &record) {
  Core *const c = &memory.core();
  const uint32_t rec = record.rec;
  const uint32_t pool = record.pool;
  const uint32_t uvScroll = record.uvScroll;
  c->gte().writeData(0, memory.mem_r32(rec + 20)); // VXY0
  uint32_t vz01 = memory.mem_r32(rec + 24);
  c->gte().writeData(2, memory.mem_r32(rec + 28)); // VXY1
  c->gte().writeData(1, vz01);                     // VZ0
  c->gte().writeData(4, memory.mem_r32(rec + 32)); // VXY2
  uint32_t vz23 = memory.mem_r32(rec + 36);
  c->gte().writeData(3, vz01 >> 16); // VZ1
  c->gte().writeData(5, vz23);       // VZ2
  c->gte().execute(0x4A280030u);     // RTPT (verts 0..2)

  uint32_t flagreg = c->gte().readControl(31);
  if ((int32_t)flagreg < 0) {
    return {};
  }
  c->gte().execute(0x4B400006u); // NCLIP (backface / MAC0)
  int32_t mac0 = (int32_t)c->gte().readData(24);
  if (mac0 <= 0) {
    return {.facedAway = true}; // backface cull
  }

  const std::array<psx::gte::ProjectedVertex, 3> screen{
      c->gte().projected(0), c->gte().projected(1), c->gte().projected(2)};
  uint32_t rgb2_src = memory.mem_r32(rec + 4);

  c->gte().writeData(0, memory.mem_r32(rec + 40)); // VXY3
  c->gte().writeData(1, vz23 >> 16);               // VZ3
  c->gte().execute(0x4A180001u);                   // RTPS (4th point, single transform)
  uint32_t flagreg2 = c->gte().readControl(31);
  if ((int32_t)flagreg2 < 0) {
    return {};
  }
  const psx::gte::ProjectedVertex corner3 = c->gte().projected(2);

  uint32_t flagbyte = rgb2_src >> 24;
  int32_t z;
  if (flagbyte == 0) {
    c->gte().execute(0x4B68002Eu); // AVSZ4 (straight OTZ average, 4 pts)
    z = (int32_t)c->gte().readData(7);
  } else {
    int32_t sz1 = (int32_t)c->gte().readData(16), sz2 = (int32_t)c->gte().readData(17),
            sz3 = (int32_t)c->gte().readData(18), sz4 = (int32_t)c->gte().readData(19);
    // 4-point variant: clamp sz1 vs sz2 and sz3 vs sz4 pairwise first, then combine — the
    // guest instruction path's exact widened form of the 3-point blend above (see FUN_801467bc decomp).
    int32_t a = sz1, b = sz2, e = sz3, f = sz4;
    if (flagbyte & 2u) {
      if (a - b >= 0) {
        a = b;
      }
      if (e - f >= 0) {
        e = f;
      }
      int32_t r = a >> 2;
      if (a - e >= 0) {
        r = e >> 2;
      }
      z = r;
    } else {
      if (a - b <= 0) {
        a = b;
      }
      if (e - f <= 0) {
        e = f;
      }
      int32_t r = a >> 2;
      if (a - e <= 0) {
        r = e >> 2;
      }
      z = r;
    }
  }

  int32_t idx = overlay_gt_otz_index(sessionOf(c).farGround, z);
  if (idx < 0) {
    return {};
  }
  // The packet, written only for a record every gate kept.
  const uint32_t rgb0_code = memory.mem_r32(rec + 0);
  const uint32_t uv23 = memory.mem_r32(rec + 16);
  const std::array words{rgb0_code & COL_MASK, // rgb0, masked (differs from GT3 leaf)
                         screen[0].word(),
                         memory.mem_r32(rec + 8),
                         (rgb0_code << 4) & COL_MASK,
                         screen[1].word(),
                         memory.mem_r32(rec + 12),
                         rgb2_src & COL_MASK,
                         screen[2].word(),
                         uv23,
                         (rgb2_src << 4) & COL_MASK,
                         corner3.word(),
                         uv23 >> 16};
  const std::array<psx::present::EmitMemory::WordVertex, 4> vertices{
      {{1, screen[0]}, {4, screen[1]}, {7, screen[2]}, {10, corner3}}};
  memory.storeWords(pool + 4, words, vertices);
  if (uvScroll != kNoScroll && (flagbyte & kScrollFlag) != 0) {
    scrollUv(memory, {.pool = pool, .uvScroll = uvScroll}, kGt4ScrolledUv);
  }
  return {.bucket = static_cast<uint32_t>(idx)};
}

uint32_t OverlayGt3Gt4::emitGt4(const psx::present::EmitMemory &memory,
                                const tomba::render::ListCall &call,
                                const Leaf &leaf,
                                const psx::present::ScreenCull &visible) {
  if (const std::optional<uint32_t> end =
          sessionOf(&memory.core()).playerModel.draw(memory, call, true, [](const tomba::render::HostRecord &) {})) {
    return *end;
  }
  const uint32_t uvScroll = leaf.uvScroll;
  uint32_t rec = call.list;
  tomba::render::OpenParts &openParts = eng(&memory.core()).openParts;
  const Part part{.call = call, .held = openParts.heldBefore(call.list), .shape = {}};
  bool dropped = part.held != nullptr && part.held->dropped;
  if (call.count == 0) {
    if (dropped) {
      closePart(memory, part, leaf, visible, tomba::render::PacketPool(memory).cursor());
    }
    openParts.release();
    return rec;
  }
  const tomba::render::PacketPool packets(memory);
  const bool water = tomba::render::WaterSurface::drawsUnderSceneCamera(memory);
  uint32_t pool = packets.cursor();
  for (uint32_t count = call.count; count != 0; count--, rec += tomba::render::kModelGt4.recordBytes) {
    packets.reserve(pool, tomba::render::kModelGt4.packetBytes);
    const RecordCall record{.rec = rec, .pool = pool, .uvScroll = uvScroll};
    const Emitted emitted = gt4Record(memory, record);
    if (emitted.bucket) {
      tomba::render::OrderingTable(memory, call.ot).link({.packet = pool, .words = 12u, .bucket = *emitted.bucket});
      if (water) {
        drawWater(memory, {.record = rec, .quad = true, .packet = pool, .ot = call.ot});
      }
      pool += tomba::render::kModelGt4.packetBytes;
    } else if (emitted.facedAway && !sessionOf(&memory.core()).farGround.drawing()) {
      dropped = true;
    } else {
      drawClipped(memory, call, uvScroll, rec, true);
    }
  }
  if (dropped) {
    closePart(memory, part, leaf, visible, pool);
  }
  openParts.release();
  packets.setCursor(pool);
  return rec;
}

const tomba::render::OpenParts::Part &OverlayGt3Gt4::partShape(const psx::present::EmitMemory &memory,
                                                               const Part &part) {
  if (!part.shape) {
    std::array<tomba::render::OpenParts::Run, 2> runs{};
    std::size_t count = 0;
    if (part.held != nullptr) {
      runs.at(count++) = part.held->run;
    }
    runs.at(count++) = {.shape = &tomba::render::kModelGt4, .list = part.call.list, .count = part.call.count};
    part.shape = eng(&memory.core()).openParts.classify(memory, std::span(runs).first(count));
  }
  return *part.shape;
}

void OverlayGt3Gt4::closePart(const psx::present::EmitMemory &memory,
                              const Part &part,
                              const Leaf &leaf,
                              const psx::present::ScreenCull &visible,
                              uint32_t pool) {
  const tomba::render::OpenParts::Part &shape = partShape(memory, part);
  for (const tomba::render::OpenParts::Cap &cap : shape.caps) {
    std::array<std::byte, tomba::render::OpenParts::kMaxRecordBytes> bytes{};
    const std::span<std::byte> body = std::span(bytes).first(cap.shape->recordBytes);
    tomba::render::OpenParts::capRecord(memory, cap, body);
    const RecordCall record{.rec = cap.record, .pool = pool, .uvScroll = leaf.uvScroll};
    const bool quad = cap.shape->cornerCount == 4;
    tomba::render::OpenParts::draw(memory,
                                   {.ot = part.call.ot,
                                    .pool = pool,
                                    .words = cap.shape->packetWords,
                                    .site = quad ? leaf.site : leaf.gt3Site,
                                    .scratch = {},
                                    .recordAt = cap.record,
                                    .record = body},
                                   [&](const psx::present::EmitMemory &hosted) {
                                     return quad ? gt4Record(hosted, record).bucket
                                                 : gt3Record(hosted, record, visible).bucket;
                                   });
  }
}

namespace {

using psx::present::EmitMemory;
using tomba::render::ListCall;

constexpr uint32_t kA08Gt3 = 0x80140FBCu;
constexpr uint32_t kA08Gt4 = 0x801411D8u;

struct LeafEntry {
  std::string_view image;
  uint32_t entry;
  bool quad;
  uint32_t uvScroll;
  uint32_t gt3; // the image's GT3 leaf, whose held back faces a GT4 leaf draws
};

// A00's leaves, copied unchanged into A07 and A0L; A08's pair adds the texture scroll.
constexpr std::array<LeafEntry, 8> kLeaves{{
    {"A00", 0x801465ECu, false, OverlayGt3Gt4::kNoScroll, 0x801465ECu},
    {"A00", 0x801467BCu, true, OverlayGt3Gt4::kNoScroll, 0x801465ECu},
    {"A07", 0x801311D0u, false, OverlayGt3Gt4::kNoScroll, 0x801311D0u},
    {"A07", 0x801313A0u, true, OverlayGt3Gt4::kNoScroll, 0x801311D0u},
    {"A0L", 0x80112DECu, false, OverlayGt3Gt4::kNoScroll, 0x80112DECu},
    {"A0L", 0x80112FBCu, true, OverlayGt3Gt4::kNoScroll, 0x80112DECu},
    {"A08", kA08Gt3, false, OverlayGt3Gt4::kA08Scroll, kA08Gt3},
    {"A08", kA08Gt4, true, OverlayGt3Gt4::kA08Scroll, kA08Gt3},
}};

template <std::size_t I> void emitAt(Core *c) {
  const ListCall call = ListCall::fromRegisters(*c);
  // A model's faces repeat each corner they share.
  const psx::cpu::ProjectionMemoScope memo(c->gte());
  const OverlayGt3Gt4::Leaf leaf{.uvScroll = kLeaves[I].uvScroll, .site = kLeaves[I].entry, .gt3Site = kLeaves[I].gt3};
  if constexpr (kLeaves[I].quad) {
    c->r[2] = OverlayGt3Gt4::emitGt4(*c, call, leaf, tomba::horizontal_cull::forDrawWindow(c));
  } else {
    c->r[2] = OverlayGt3Gt4::emitGt3(*c, call, leaf, tomba::horizontal_cull::forDrawWindow(c));
  }
}

template <std::size_t... I>
void declareLeaves(native::NativeOverrideCatalog &natives, std::index_sequence<I...> /*unused*/) {
  (natives.declareOverlay(
       kLeaves[I].image, kLeaves[I].entry, kLeaves[I].quad ? "OverlayGt3Gt4::gt4" : "OverlayGt3Gt4::gt3", &emitAt<I>),
   ...);
}

} // namespace

void OverlayGt3Gt4::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A00", 0x80146478u, "&OverlayGt3Gt4::submitBlock", &OverlayGt3Gt4::submitBlock);
  declareLeaves(natives, std::make_index_sequence<kLeaves.size()>{});
}

} // namespace tomba

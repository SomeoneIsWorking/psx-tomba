// game/render/overlay_ground_gt3gt4.cpp — native mirror of the A00-overlay GROUND/SCENE
// GT3/GT4 packet-emitter pair (FUN_8013FB88/8013FE58) + their entity-loop caller (FUN_801401B8).
//
// WIRED + SBS-gated — see overlay_ground_gt3gt4.h banner. Two things fixed in this session
// against authenticated executable/overlay evidence overlay guest 0x801401B8 (ground truth):
//   (1) BUG: entityLoop's ground-record lookup did an extra pointer dereference
//       (`rec = mem_r32(table+idx*4); counts = mem_r32(rec+0); recBase = rec+4`). Ground truth
//       has NO second dereference — `table+idx*4` IS the counts word's own address, and
//       `table+idx*4+4` IS recBase (the table holds inline per-slot data: header word then the
//       GT3-then-GT4 record array, not a pointer to a separate struct). Fixed below.
//   (2) entityLoop's 40-byte guest frame only spills and restores registers no leaf changes; it is not stored.
//
// RE: read directly off the recorded binary evidence's register-accurate translation (the project
// convention for GTE-heavy leaves — authenticated executable/overlay evidence overlay guest 0x8013FB88/801401B8,
// authenticated executable/overlay evidence overlay guest 0x8013FE58 — Ghidra's COP2 decompilation garbles GTE
// register indices into placeholder immediates, so the recorded binary evidence's literal per-instruction C is
// the more precise source here, same as overlay_gt3gt4.cpp's own RE note).
//
// SIBLING of the field-object pair (game/render/overlay_gt3gt4.cpp, FUN_801465EC/801467BC,
// ALREADY OWNED + SBS-gated). docs/engine_re.md's "GAME-STAGE OBJECT PIPELINE" step 7 names this
// pair explicitly as the OTHER (ground/scene) copy: "...ground/scene entities go
// 0x8003D0BC -> 0x801401B8 (entity loop) -> 0x8013FE58/0x8013FB88 (overlay GT4/GT3 submitters)".
// Same overall shape (GTE RTPT/RTPS + NCLIP + AVSZ-or-custom-blend -> packet-pool bump allocator
// + OT linked list) but genuinely DIFFERENT in several concrete ways from the field pair —
// preserved literally below, NOT "fixed" to match:
//   - GT3's rec+4 colour word (rgb1/rgb2) masks with 0x00F0F0F0 (drops the top byte entirely),
//     not the field pair's COL_MASK 0xFFF0F0F0.
//   - GT4's rec+0 colour word (rgb0/rgb1) masks with the STANDARD 0xFFF0F0F0, but its rec+4
//     word (rgb2/rgb3) masks with 0x00F0F0F0 — a per-slot mix, not a uniform choice.
//   - GT3's rgb0|code word is written UNMASKED (raw) — this asymmetry IS shared with the field
//     GT3 leaf (verified: same pattern), so it's a genuine cross-cutting PSX packet-format trait,
//     not a copy-paste bug.
//   - The near-plane Z-select for a nonzero flag byte is a TRUE 3-way (GT3) / 4-way (GT4)
//     min-or-max of the raw SZ FIFO values, selected by flag&3 (1=>max/far, 2=>min/near, 0=>the
//     ordinary AVSZ3/4 average) — verified by fully unrolling both stack-spill branches by hand
//     (OrderingTable::extremeDepth). This differs from the field pair's flag&2 pairwise-clamp
//     encoding (mathematically equivalent to min/max of 3, but a DIFFERENT flag-bit convention —
//     do not conflate the two encodings when a future session wires this).
//
// Host form (plan 0074 unit 2): the GTE work and gates run as the guest's do, the FLAG/OTZ temps the guest spills to
// the scratchpad and the depth slots it spills below sp stay in host locals, and a record's packet words are written
// only once it passes every gate; a rejected record leaves the pool as it found it.
#include "overlay_ground_gt3gt4.h"

#include "fence_slab.h"
#include "ladder_model.h"
#include "sand_heap.h"
#include "water_surface.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "guest_ordering_table.h"
#include "horizontal_visibility_cull.h"
#include "list_job.h"
#include "model_packet.h"
#include <array>
#include <cstdint>
#include <lucent/log.h>
#include <span>
#include <string_view>

// -- colour masks: the STANDARD field-pair mask (rgb0 slot of GT4 only) vs the ground-specific
//    "drop the whole top byte" mask (every other colour slot in both ground leaves).
#define COL_MASK_STD 0xFFF0F0F0u
#define COL_MASK_GROUND 0x00F0F0F0u

// -- OT tag word counts.
#define TAG_WORDS_GT3 9u  // 36-byte GT3 packet body (9 words)
#define TAG_WORDS_GT4 12u // 52-byte GT4 packet body (13 words incl. tag)

// -- OT-index compute: guest 0x8013FB88's one gate is unsigned `(idx - 4) < 2044`, i.e. [4, 2047],
//    unlike the field pair's exclusive (4, 0x7FF) in overlay_gt3gt4.cpp.
namespace tomba {

constexpr auto kGround = tomba::render::WaterSurface::Source::Ground;

static int32_t ground_otz_index(int32_t z) {
  using tomba::render::OrderingTable;
  return OrderingTable::bucketOf(z);
}

namespace {

// Twice the signed area of the corners RTPT left, at their places: NCLIP's MAC0 before whole pixels.
float placedArea(Core &core) {
  const GtePlace p0 = core.gte().projected(0).place();
  const GtePlace p1 = core.gte().projected(1).place();
  const GtePlace p2 = core.gte().projected(2).place();
  return ((p1.x - p0.x) * (p2.y - p0.y)) - ((p2.x - p0.x) * (p1.y - p0.y));
}

} // namespace

// FUN_8013FB88 — ground/scene POLY_GT3. Record = 36 bytes: {+0 rgb0|code, +4 rgb1(rgb2=rgb1<<4)|flag@[31:24],
// +8 uv0|clut, +12 uv1|tpage, +16 VXY0, +20 VZ0(lo)|VZ1(hi), +24 VXY1, +28 VXY2, +32 VZ2(lo)|uv2hi(hi)}.
// Packet = 40 bytes: {+0 tag(9<<24|next), +4 rgb0|code raw, +8 SXY0, +12 uv0|clut, +16 rgb1&COL_MASK_GROUND,
// +20 SXY1, +24 uv1|tpage, +28 rgb2&COL_MASK_GROUND, +32 SXY2, +36 uv2hi (16-bit)}.
// Flag&3==1 takes the farthest SZ, ==2 the nearest (OrderingTable::extremeDepth); else AVSZ3.
uint32_t OverlayGroundGt3Gt4::emitGt3(const psx::present::EmitMemory &memory,
                                      const tomba::render::ListCall &call,
                                      const ListDepth &depth,
                                      Facing facing) {
  uint32_t rec = call.list, count = call.count;
  if (count == 0) {
    return rec;
  }

  const tomba::render::PacketPool packets(memory);
  const tomba::render::OrderingTable table(memory, call.ot);
  const psx::present::ScreenCull visible = tomba::horizontal_cull::forDrawWindow(&memory.core());
  tomba::render::ShoreWater *const shore = ModSettings::seaAndSky() ? &sessionOf(&memory.core()).shoreWater : nullptr;
  const bool water = !memory.hosted() && ModSettings::betterWater();
  const bool solid = !memory.hosted() && ModSettings::solidObjects();
  uint32_t pool = packets.cursor();

  for (; count != 0; count--, rec += kGt3Bytes) {
    packets.reserve(pool, tomba::render::kModelGt3.packetBytes);
    const Emitted emitted = gt3Record(memory, {.rec = rec, .pool = pool, .depth = depth, .visible = visible}, facing);
    if (emitted.bucket) {
      table.link({.packet = pool, .words = TAG_WORDS_GT3, .bucket = *emitted.bucket});
      if (water && tomba::render::WaterSurface::isSurface(memory, rec, kGround)) {
        sessionOf(&memory.core())
            .waterSurface.draw(memory, {.record = rec, .quad = false, .packet = pool, .ot = call.ot}, kGround);
      }
      pool += 40;
      if (solid && tomba::render::SandHeap::isFace(memory, rec)) {
        pool = tomba::render::SandHeap::draw(
            memory, {.record = rec, .quad = false, .end = pool, .ot = call.ot, .bucket = *emitted.bucket});
      }
    } else if (emitted.sliver) {
      drawSliver(memory, call, {.rec = rec, .pool = pool, .depth = depth, .visible = visible}, false);
    }
    if (shore != nullptr && (emitted.bucket || emitted.sliver)) {
      shore->note(memory, rec, false);
    }
  }

  packets.setCursor(pool);
  return rec;
}

// FUN_8013FE58 — ground/scene POLY_GT4. Record = 44 bytes: {+0 rgb0(rgb1=rgb0<<4)|code,
// +4 rgb2(rgb3=rgb2<<4)|flag@[31:24], +8 uv0, +12 uv1, +16 uv2(lo)|uv3(hi), +20 VXY0, +24 VZ0(lo)|VZ1(hi), +28 VXY1,
// +32 VXY2, +36 VZ2(lo)|VZ3(hi), +40 VXY3}. Packet = 52 bytes: {+0 tag(12<<24|next), +4 rgb0&COL_MASK_STD, +8 SXY0,
// +12 uv0, +16 rgb1&COL_MASK_GROUND, +20 SXY1, +24 uv1, +28 rgb2&COL_MASK_GROUND, +32 SXY2, +36 uv2,
// +40 rgb3&COL_MASK_GROUND, +44 SXY3, +48 uv3}.
uint32_t OverlayGroundGt3Gt4::emitGt4(const psx::present::EmitMemory &memory,
                                      const tomba::render::ListCall &call,
                                      const ListDepth &depth,
                                      Facing facing) {
  uint32_t rec = call.list, count = call.count;
  if (count == 0) {
    return rec;
  }

  const tomba::render::PacketPool packets(memory);
  const tomba::render::OrderingTable table(memory, call.ot);
  const psx::present::ScreenCull visible = tomba::horizontal_cull::forDrawWindow(&memory.core());
  tomba::render::ShoreWater *const shore = ModSettings::seaAndSky() ? &sessionOf(&memory.core()).shoreWater : nullptr;
  const bool fences = !memory.hosted() && ModSettings::solidObjects();
  const bool water = !memory.hosted() && ModSettings::betterWater();
  uint32_t pool = packets.cursor();

  for (; count != 0; count--, rec += kGt4Bytes) {
    packets.reserve(pool, tomba::render::kModelGt4.packetBytes);
    const Emitted emitted = gt4Record(memory, {.rec = rec, .pool = pool, .depth = depth, .visible = visible}, facing);
    if (emitted.bucket) {
      table.link({.packet = pool, .words = TAG_WORDS_GT4, .bucket = *emitted.bucket});
      const uint32_t packet = pool;
      pool += 52;
      if (water && tomba::render::WaterSurface::isSurface(memory, rec, kGround)) {
        sessionOf(&memory.core())
            .waterSurface.draw(memory, {.record = rec, .quad = true, .packet = packet, .ot = call.ot}, kGround);
      } else if (fences && tomba::render::FenceSlab::isFence(memory, rec)) {
        pool =
            sessionOf(&memory.core())
                .fenceSlab.draw(
                    memory, {.record = rec, .packet = packet, .end = pool, .ot = call.ot, .bucket = *emitted.bucket});
      } else if (fences && tomba::render::SandHeap::isFace(memory, rec)) {
        pool = tomba::render::SandHeap::draw(
            memory, {.record = rec, .quad = true, .end = pool, .ot = call.ot, .bucket = *emitted.bucket});
      } else if (fences && tomba::render::LadderModel::isLadder(memory, rec)) {
        pool =
            sessionOf(&memory.core())
                .ladderModel.draw(
                    memory, {.record = rec, .packet = packet, .end = pool, .ot = call.ot, .bucket = *emitted.bucket});
      }
    } else if (emitted.sliver) {
      drawSliver(memory, call, {.rec = rec, .pool = pool, .depth = depth, .visible = visible}, true);
    }
    if (shore != nullptr && (emitted.bucket || emitted.sliver)) {
      shore->note(memory, rec, true);
    }
  }

  packets.setCursor(pool);
  return rec;
}

// The guest's GTE work, gates and packet words; the packet is written only for a record that passes every gate.
OverlayGroundGt3Gt4::Emitted
OverlayGroundGt3Gt4::gt3Record(const psx::present::EmitMemory &memory, const RecordCall &record, Facing facing) {
  const uint32_t rec = record.rec;
  const uint32_t pool = record.pool;
  Core *const c = &memory.core();
  psx::cpu::Gte &gte = c->gte();
  gte.writeData(0, memory.mem_r32(rec + 16)); // VXY0
  const uint32_t vz01 = memory.mem_r32(rec + 20);
  gte.writeData(2, memory.mem_r32(rec + 24)); // VXY1
  gte.writeData(1, vz01);                     // VZ0
  gte.writeData(4, memory.mem_r32(rec + 28)); // VXY2
  gte.writeData(3, vz01 >> 16);               // VZ1
  const uint32_t vz2 = memory.mem_r32(rec + 32);
  gte.writeData(5, vz2);    // VZ2(lo)|uv2hi(hi)
  gte.execute(0x4A280030u); // RTPT
  if (static_cast<int32_t>(gte.readControl(31)) < 0) {
    return {}; // GTE FLAG error
  }

  gte.execute(0x4B400006u); // NCLIP
  const auto area = static_cast<int32_t>(gte.readData(24));
  const bool front = facing == Facing::Both ? area != 0 : facing == Facing::Words ? area > 0 : placedArea(*c) > 0.0f;
  if (!front) {
    return {.sliver = facing == Facing::Words && placedArea(*c) > 0.0f};
  }

  const std::array<psx::gte::ProjectedVertex, 3> screen{gte.projected(0), gte.projected(1), gte.projected(2)};
  std::uint32_t sx[3];
  std::uint32_t sy[3];
  for (std::size_t n = 0; n < screen.size(); ++n) {
    sx[n] = screen[n].word() & 0xFFFFu;
    sy[n] = screen[n].word() >> 16;
  }
  if (!record.visible.keeps(sx, sy, 3, psx::present::CornerDomain::Packed16)) {
    return {};
  }

  const uint32_t rgb1_src = memory.mem_r32(rec + 4);
  const uint32_t mode = (rgb1_src >> 24) & 3u;
  int32_t z;
  if (mode == 1u || mode == 2u) {
    const std::array sz{static_cast<int32_t>(gte.readData(17)),
                        static_cast<int32_t>(gte.readData(18)),
                        static_cast<int32_t>(gte.readData(19))};
    z = tomba::render::OrderingTable::extremeDepth(mode == 1u || !record.depth.modeTwoNearest, sz);
    if (mode == record.depth.biasedMode) {
      z += kModeBias;
    }
  } else {
    gte.execute(0x4B58002Du); // AVSZ3
    z = static_cast<int32_t>(gte.readData(7));
  }
  const int32_t idx = ground_otz_index(z);
  if (idx < 0) {
    return {};
  }

  const std::array words{memory.mem_r32(rec + 0), // rgb0|code, unmasked
                         screen[0].word(),
                         memory.mem_r32(rec + 8),
                         rgb1_src & COL_MASK_GROUND,
                         screen[1].word(),
                         memory.mem_r32(rec + 12),
                         (rgb1_src << 4) & COL_MASK_GROUND,
                         screen[2].word()};
  const std::array<psx::present::EmitMemory::WordVertex, 3> vertices{{{1, screen[0]}, {4, screen[1]}, {7, screen[2]}}};
  memory.storeWords(pool + 4, words, vertices);
  memory.mem_w16(pool + 36, static_cast<uint16_t>(vz2 >> 16)); // uv2hi
  return {.bucket = static_cast<uint32_t>(idx)};
}

OverlayGroundGt3Gt4::Emitted
OverlayGroundGt3Gt4::gt4Record(const psx::present::EmitMemory &memory, const RecordCall &record, Facing facing) {
  const uint32_t rec = record.rec;
  const uint32_t pool = record.pool;
  Core *const c = &memory.core();
  psx::cpu::Gte &gte = c->gte();
  gte.writeData(0, memory.mem_r32(rec + 20)); // VXY0
  const uint32_t vz01 = memory.mem_r32(rec + 24);
  gte.writeData(2, memory.mem_r32(rec + 28)); // VXY1
  gte.writeData(1, vz01);                     // VZ0
  gte.writeData(4, memory.mem_r32(rec + 32)); // VXY2
  gte.writeData(3, vz01 >> 16);               // VZ1
  const uint32_t vz23 = memory.mem_r32(rec + 36);
  gte.writeData(5, vz23);   // VZ2
  gte.execute(0x4A280030u); // RTPT (verts 0..2)
  if (static_cast<int32_t>(gte.readControl(31)) < 0) {
    return {};
  }

  gte.execute(0x4B400006u); // NCLIP
  const auto area = static_cast<int32_t>(gte.readData(24));
  const bool front = facing == Facing::Both ? area != 0 : facing == Facing::Words ? area > 0 : placedArea(*c) > 0.0f;
  if (!front) {
    return {.sliver = facing == Facing::Words && placedArea(*c) > 0.0f};
  }

  std::array<psx::gte::ProjectedVertex, 4> screen{gte.projected(0), gte.projected(1), gte.projected(2), {}};
  gte.writeData(0, memory.mem_r32(rec + 40)); // VXY3
  gte.writeData(1, vz23 >> 16);               // VZ3
  gte.execute(0x4A180001u);                   // RTPS (4th point)
  if (static_cast<int32_t>(gte.readControl(31)) < 0) {
    return {};
  }
  screen[3] = gte.projected(2);

  std::uint32_t sx[4];
  std::uint32_t sy[4];
  for (std::size_t n = 0; n < screen.size(); ++n) {
    sx[n] = screen[n].word() & 0xFFFFu;
    sy[n] = screen[n].word() >> 16;
  }
  if (!record.visible.keeps(sx, sy, 4, psx::present::CornerDomain::Packed16)) {
    return {};
  }

  const uint32_t rec4 = memory.mem_r32(rec + 4);
  const uint32_t mode = (rec4 >> 24) & 3u;
  int32_t z;
  if (mode == 1u || mode == 2u) {
    const std::array sz{static_cast<int32_t>(gte.readData(16)),
                        static_cast<int32_t>(gte.readData(17)),
                        static_cast<int32_t>(gte.readData(18)),
                        static_cast<int32_t>(gte.readData(19))};
    z = tomba::render::OrderingTable::extremeDepth(mode == 1u || !record.depth.modeTwoNearest, sz);
    if (mode == record.depth.biasedMode) {
      z += kModeBias;
    }
  } else {
    gte.execute(0x4B68002Eu); // AVSZ4
    z = static_cast<int32_t>(gte.readData(7));
  }
  const int32_t idx = ground_otz_index(z);
  if (idx < 0) {
    return {};
  }

  const uint32_t hdr0 = memory.mem_r32(rec + 0);
  const uint32_t uv23 = memory.mem_r32(rec + 16);
  const std::array words{hdr0 & COL_MASK_STD,
                         screen[0].word(),
                         memory.mem_r32(rec + 8),
                         (hdr0 << 4) & COL_MASK_GROUND,
                         screen[1].word(),
                         memory.mem_r32(rec + 12),
                         rec4 & COL_MASK_GROUND,
                         screen[2].word(),
                         uv23,
                         (rec4 << 4) & COL_MASK_GROUND,
                         screen[3].word(),
                         uv23 >> 16};
  const std::array<psx::present::EmitMemory::WordVertex, 4> vertices{
      {{1, screen[0]}, {4, screen[1]}, {7, screen[2]}, {10, screen[3]}}};
  memory.storeWords(pool + 4, words, vertices);
  return {.bucket = static_cast<uint32_t>(idx)};
}

void OverlayGroundGt3Gt4::drawSliver(const psx::present::EmitMemory &memory,
                                     const tomba::render::ListCall &call,
                                     const RecordCall &record,
                                     bool quad) {
  Core &core = memory.core();
  const uint32_t words = quad ? TAG_WORDS_GT4 : TAG_WORDS_GT3;
  psx::present::HostMemory host;
  host.zero(record.pool, (words + 1u) * 4u);
  const psx::present::EmitMemory hosted(core, host);
  const GteRawState gte = core.gte().saveRaw();
  const Emitted placed = quad ? gt4Record(hosted, record, Facing::Places) : gt3Record(hosted, record, Facing::Places);
  core.gte().restoreRaw(gte);
  if (!placed.bucket) {
    return;
  }
  std::array<uint32_t, TAG_WORDS_GT4> body{};
  std::array<psx::gte::WordPlace, TAG_WORDS_GT4> places{};
  hosted.readWords(record.pool + 4u, std::span(body).first(words));
  hosted.readPlaces(record.pool + 4u, std::span(places).first(words));
  const tomba::render::OrderingTable table(memory, call.ot);
  core.hostPackets.insertAfter(core,
                               table.slot(tomba::render::OrderingTable::kFarthestBucket),
                               table.slot(*placed.bucket),
                               {std::span(body).first(words), std::span(places).first(words)},
                               kEntityLoop);
}

#define CAMERA_GTE_CTRL 0x1F8000F8u

// FUN_801401B8 — the ground-entity render list walker. list=a0: +6 (u8) entry count, +12 (u32)
// pointer table base, +16.. (u16 index array, one per entry). Loads the SHARED camera GTE
// control-register block once (CR0..7 from scratchpad 0x1F8000F8, the SAME "camera" block
// docs/engine_re.md's render-command-flush note names as feeding the mode dispatcher), then for
// each list entry: table[idx] -> a per-object record whose +0 word packs {lo byte: GT3 count,
// (word>>16)&0xff: GT4 count} and whose +4 points at the actual GT3-record-then-GT4-record
// array gt3()/gt4() walk, under the active OT.
void OverlayGroundGt3Gt4::entityLoop(Core *c) {
  uint32_t list = c->r[4];

  // The guest's 40-byte frame only spills and restores r16-r20 and ra, which no leaf changes.
  uint8_t count = c->mem_r8(list + 6);

  uint32_t otBase = tomba::render::OrderingTable::active(*c).base();
  uint32_t table = c->mem_r32(list + 12);

  // An empty list returns before the camera load and leaves CR0-7 as the caller had them.
  if (count != 0) {
    for (int i = 0; i < 8; i++) {
      c->gte().writeControl((uint32_t)i, c->mem_r32(CAMERA_GTE_CTRL + (uint32_t)i * 4));
    }
  }

  // A00's gather keeps every cell, past the list's room too (GroundFootprint::list); other lists are the guest's.
  const std::span<const tomba::render::GroundFootprint::Listed> held = eng(c).groundFootprint.listed(c, list);
  const std::size_t listed = held.empty() ? count : held.size();
  for (std::size_t n = 0; n < listed; ++n) {
    const uint16_t idx = held.empty() ? c->mem_r16(list + 16u + static_cast<uint32_t>(n) * 2u) : held[n].slot;
    const Facing facing = held.empty() || held[n].framed ? Facing::Words : Facing::Both;
    // FIX (2026-07-08): a prior draft added a spurious extra pointer dereference here
    // (`rec = mem_r32(table+idx*4); counts = mem_r32(rec+0); recBase = rec+4`). Ground truth
    // (overlay guest 0x801401B8) has only ONE dereference: `table+idx*4` IS the counts word's own
    // address (r16 = mem_r32(table+idx*4) used directly as the packed count word, never
    // re-dereferenced), and `table+idx*4+4` IS recBase — the table holds INLINE per-slot data
    // (header word then the GT3-then-GT4 record array), not a pointer to a separate struct.
    uint32_t tableSlot = table + (uint32_t)idx * 4;
    uint32_t counts = c->mem_r32(tableSlot);
    uint32_t recBase = tableSlot + 4;

    c->r[4] = recBase;
    c->r[5] = otBase;
    c->r[6] = counts & 0xFFu;
    leaf(c, false, kA00.gt3, facing);
    recBase = c->r[2];

    c->r[4] = recBase;
    c->r[5] = otBase;
    c->r[6] = (counts >> 16) & 0xFFu;
    leaf(c, true, kA00.gt4, facing);
  }
}

void OverlayGroundGt3Gt4::leaf(Core *c, bool quad, const ListDepth &depth, Facing facing) {
  const tomba::render::ListCall call = tomba::render::ListCall::fromRegisters(*c);
  // A cell's records share corners: the village projects each about 3.6 times.
  const psx::cpu::ProjectionMemoScope memo(c->gte());
  c->r[2] = quad ? emitGt4(*c, call, depth, facing) : emitGt3(*c, call, depth, facing);
}

namespace {

template <bool Quad, const OverlayGroundGt3Gt4::Variant &Data> void emitAt(Core *c) {
  OverlayGroundGt3Gt4::leaf(c, Quad, Quad ? Data.gt4 : Data.gt3, OverlayGroundGt3Gt4::Facing::Words);
}

constexpr const auto &kA00 = OverlayGroundGt3Gt4::kA00;
constexpr const auto &kFarthest = OverlayGroundGt3Gt4::kFarthest;
constexpr const auto &kA0L = OverlayGroundGt3Gt4::kA0L;

struct Copy {
  std::string_view image;
  std::uint32_t gt3;
  std::uint32_t gt4;
  psx::cpu::NativeFunction gt3Body;
  psx::cpu::NativeFunction gt4Body;
};

// The A00 pair; the scenery walkers A02 0x80124CB8, A07 0x8012DA14 and A0L 0x8010B0B8 call their copies.
constexpr Copy kCopies[] = {
    {"A00", 0x8013FB88u, 0x8013FE58u, &emitAt<false, kA00>, &emitAt<true, kA00>},
    {"A02", 0x801246A4u, 0x8012496Cu, &emitAt<false, kFarthest>, &emitAt<true, kFarthest>},
    {"A07", 0x8012C7E0u, 0x8012CAA8u, &emitAt<false, kFarthest>, &emitAt<true, kFarthest>},
    {"A0L", 0x8010AA4Cu, 0x8010AD40u, &emitAt<false, kA0L>, &emitAt<true, kA0L>},
};

} // namespace

void OverlayGroundGt3Gt4::registerOverrides(native::NativeOverrideCatalog &natives) {
  for (const Copy &copy : kCopies) {
    natives.declareOverlay(copy.image, copy.gt3, "OverlayGroundGt3Gt4::gt3", copy.gt3Body);
    natives.declareOverlay(copy.image, copy.gt4, "OverlayGroundGt3Gt4::gt4", copy.gt4Body);
  }
  // Each listed table slot is the drawn object; gt3/gt4 name its records.
  natives.declareOverlay("A00", kEntityLoop, "&OverlayGroundGt3Gt4::entityLoop", &OverlayGroundGt3Gt4::entityLoop);
}

OverlayGroundGt3Gt4::Record
OverlayGroundGt3Gt4::record(const psx::present::EmitMemory &memory, uint32_t rec, bool quad) {
  const auto xy = [&](uint32_t at) {
    return std::pair{(int16_t)memory.mem_r16(at), (int16_t)memory.mem_r16(at + 2u)};
  };
  struct At {
    uint32_t xy, z, rgb, uv;
  };
  const auto corner = [&](const At &at) {
    const auto [x, y] = xy(at.xy);
    return RecordCorner{x, y, (int16_t)memory.mem_r16(at.z), at.rgb, memory.mem_r16(at.uv)};
  };
  const uint32_t head = memory.mem_r32(rec + 0u);
  const uint32_t second = memory.mem_r32(rec + 4u);
  Record out{.clut = memory.mem_r16(rec + kClutAt), .texPage = memory.mem_r16(rec + kPageAt), .corners = quad ? 4 : 3};
  if (quad) {
    out.corner = {corner({.xy = rec + 20u, .z = rec + 24u, .rgb = head & COL_MASK_GROUND, .uv = rec + 8u}),
                  corner({.xy = rec + 28u, .z = rec + 26u, .rgb = (head << 4u) & COL_MASK_GROUND, .uv = rec + 12u}),
                  corner({.xy = rec + 32u, .z = rec + 36u, .rgb = second & COL_MASK_GROUND, .uv = rec + 16u}),
                  corner({.xy = rec + 40u, .z = rec + 38u, .rgb = (second << 4u) & COL_MASK_GROUND, .uv = rec + 18u})};
  } else {
    out.corner = {corner({.xy = rec + 16u, .z = rec + 20u, .rgb = head & 0x00FFFFFFu, .uv = rec + 8u}),
                  corner({.xy = rec + 24u, .z = rec + 22u, .rgb = second & COL_MASK_GROUND, .uv = rec + 12u}),
                  corner({.xy = rec + 28u, .z = rec + 32u, .rgb = (second << 4u) & COL_MASK_GROUND, .uv = rec + 34u}),
                  {}};
  }
  return out;
}

void OverlayGroundGt3Gt4::markDepth(Core &core) {
  // The leaves run inside entityLoop, so its entry is their vertices' site; depth is SZ.
  core.depthTest.mark(kEntityLoop, psx::present::DepthOrder::Polygon, kBucketDepth);
}

} // namespace tomba

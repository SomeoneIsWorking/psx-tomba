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
//   (2) GAP: entityLoop's own real 40-byte guest-stack frame (`addiu sp,-40`, spills at
//       +16(r16)/+20(r17)/+24(r18)/+28(r19)/+32(r20)/+36(ra)) was not mirrored at all (the
//       file's own prior banner flagged this honestly). Mirrored below per CLAUDE.md's "MIRROR
//       THE GUEST STACK" directive, same wrapFrame idiom as game/render/cull.cpp: spill the
//       CALLER's live incoming values, run the body (host locals — nothing else touches these
//       registers mid-call), restore, ascend.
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
//   - GT3 also stages a 16-bit uv2-hi word at packet offset +36 (mem_w16, from the upper half of
//     rec+32) that the field GT3 leaf's OWN port does not currently write (its comment documents
//     the field position but the already-landed body never stores it) — reproduced here because
//     it IS a real guest write the guest instruction path performs; left as an open question for whoever
//     next audits the field leaf's byte-exactness, not "fixed" on either side here.
//
// Guest-stack frames: MIRRORED per CLAUDE.md ("guest-stack frames: MIRROR, never revert/
// exclude") — gt3's real frame is `addiu sp,-24` (6 words: two 3-slot scratch groups for the
// unrolled min/max, no saved registers); gt4's is `addiu sp,-32` (8 words: two 4-slot groups);
// entityLoop's is `addiu sp,-40` with 6 real register spills (s0..s4/ra equivalents + return
// address) around its two call sites. All descend/spill/ascend on the REAL c->r[29], matching
// game/render/cull.cpp's Cull::wrapFrame idiom.
#include "overlay_ground_gt3gt4.h"

#include "fence_slab.h"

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

// -- the two fixed SCRATCHPAD words this leaf pair uses as spilled locals (0x1F800000/0x1F800004
//    — literal PSX addresses baked into the guest MIPS, not a tuning constant): the guest instruction path
//    body spills its "GTE FLAG / MAC0 sign" temp to +0 and its "OTZ pick" temp to +4. Scratchpad
//    is part of the SBS-compared state, so these MUST be real c->mem_w32 writes, not C++ locals.
#define SCRATCH_FLAG_TMP 0x1F800000u
#define SCRATCH_OTZ_TMP 0x1F800004u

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

// Flag&3==1 takes the farthest SZ, ==2 the nearest; both end in the guest's `>> 2` before the OTZ
// store (L_8013FD38 and L_80140100), which the AVSZ path does not have.
// FUN_8013FB88 — ground/scene POLY_GT3 emit. Record = 36 bytes, SAME field layout as the
// field-object GT3 leaf: {+0 rgb0|code, +4 rgb1(rgb2=rgb1<<4)|flag@[31:24], +8 uv0|clut,
// +12 uv1|tpage, +16 VXY0, +20 VZ0(lo)|VZ1(hi), +24 VXY1, +28 VXY2, +32 VZ2(lo)|uv2hi(hi)}.
// Output packet = 40 bytes: {+0 tag(len=9<<24|next), +4 rgb0|code RAW (unmasked, matches the
// field leaf's own asymmetry), +8 SXY0, +12 uv0|clut, +16 rgb1&COL_MASK_GROUND, +20 SXY1,
// +24 uv1|tpage, +28 rgb2&COL_MASK_GROUND, +32 SXY2, +36 uv2hi (16-bit)}.
//
// WRITE-ORDER FIX (2026-07-10, convergence-agent): a prior draft grouped rgb2/uv0/uv1 into one
// block placed AFTER the on-screen tests. Ground truth (`overlay guest 0x8013FB88`, re-read
// instruction-by-instruction this session) writes uv0 (pool+12) and uv1 (pool+24) UNCONDITIONALLY
// right after RTPT — BEFORE the GTE-FLAG check, BEFORE NCLIP, BEFORE the backface/on-screen gates
// — while rgb2 (pool+28) stays where it was, genuinely AFTER the on-screen tests. This is NOT
// cosmetic: for a REJECTED record (one that fails a LATER gate — GTE FLAG, backface, on-screen,
// or the OTZ range check), gen has ALREADY written pool+12/pool+24 as dead-but-real bump-allocator
// scratch before bailing, while the prior draft's native body — gating uv0/uv1 behind the SAME
// late block as rgb2 — never wrote them for that rejected record at all. When a LATER record from
// a different emitter (or a later loop iteration) reuses that exact pool address, the two engines'
// "dead" leftover bytes differ — the f158 packet-pool `sbs-div` residual (docs/findings/render.md).
// Fix: uv0/uv1 moved to fire exactly where gen fires them (right after RTPT, unconditional).
// ORACLE: overlay guest 0x8013FB88 (tools/dynamic differential evidence equivalence-gate marker; see
// docs/port-framework.md)
uint32_t OverlayGroundGt3Gt4::emitGt3(const psx::present::EmitMemory &memory,
                                      const tomba::render::ListCall &call,
                                      const ListDepth &depth) {
  uint32_t rec = call.list, count = call.count;
  if (count == 0) {
    return rec;
  }

  const tomba::render::PacketPool packets(memory);
  uint32_t pool = packets.cursor();
  const uint32_t sp = call.sp; // the real frame below it is 6 scratch words, no spills

  for (; count != 0; count--, rec += 36) {
    packets.reserve(pool, tomba::render::kModelGt3.packetBytes);
    const Emitted emitted = gt3Record(memory, rec, pool, sp, depth, Facing::Words);
    if (emitted.bucket) {
      tomba::render::OrderingTable(memory, call.ot)
          .link({.packet = pool, .words = TAG_WORDS_GT3, .bucket = *emitted.bucket});
      pool += 40;
    } else if (emitted.sliver) {
      drawSliver(memory, call, rec, pool, depth, false);
    }
    if ((emitted.bucket || emitted.sliver) && ModSettings::seaAndSky()) {
      sessionOf(&memory.core()).shoreWater.note(memory, rec, false);
    }
  }

  packets.setCursor(pool);
  return rec;
}

// FUN_8013FE58 — ground/scene POLY_GT4 emit. Record = 44 bytes: {+0 rgb0(rgb1=rgb0<<4)|code,
// +4 rgb2(rgb3=rgb2<<4)|flag@[31:24], +8 uv0, +12 uv1, +16 uv2(lo)|uv3(hi), +20 VXY0,
// +24 VZ0(lo)|VZ1(hi), +28 VXY1, +32 VXY2, +36 VZ2(lo)|VZ3(hi), +40 VXY3}. Output packet = 52
// bytes: {+0 tag(len=12<<24|next), +4 rgb0&COL_MASK_STD, +8 SXY0, +12 uv0, +16 rgb1&
// COL_MASK_GROUND, +20 SXY1, +24 uv1, +28 rgb2&COL_MASK_GROUND, +32 SXY2, +36 uv2, +40
// rgb3&COL_MASK_GROUND, +44 SXY3, +48 uv3}. Note the PER-SLOT mask mix (rgb0 standard, rgb1-3
// ground) — verified against the guest instruction path, not simplified to one constant.
//
// WRITE-ORDER FIX (2026-07-10, convergence-agent): same class of bug as gt3 above, found by fully
// re-reading `overlay guest 0x8013FE58` instruction-by-instruction (a prior draft's block-grouped
// uv0/rgb2/rgb3/uv1/uv2/uv3 writes right after the backface gate did NOT match gen's real,
// interleaved gate/write order). Ground truth's actual order per record:
//   rgb0(pool+4) -> RTPT -> rgb1(pool+16) -> [load rec4] -> GTE-FLAG#1 gate -> NCLIP ->
//   uv0(pool+12) -> MAC0/backface gate -> SXY0/1/2 -> [GTE-write VXY3/VZ3] -> rgb2(pool+28) ->
//   RTPS -> rgb3(pool+40) -> uv1(pool+24) -> GTE-FLAG#2 gate -> SXY3(pool+44) -> on-screen X/Y
//   gates -> OTZ range gate -> uv2(pool+36)/uv3(pool+48) [LATEST — only once fully accepted] ->
//   OT link. Two consequences the prior draft's block grouping got wrong for a REJECTED record:
//   uv0 is written UNCONDITIONALLY right after NCLIP (before the backface gate — gen has already
//   written it even for a backface-culled record), and uv2/uv3 are written ONLY once the record
//   clears every gate including the OTZ range check (the prior draft wrote them right after the
//   backface gate, i.e. for records that get rejected LATER by the on-screen or OTZ gates, when
//   gen never touches pool+36/+48 at all for that same rejected record). This exact mismatch —
//   native leaving real uv2/uv3 content in a "dead" pool slot that gen leaves untouched — is the
//   f158 packet-pool `sbs-div` residual (docs/findings/render.md): a LATER record (from this same
//   emitter or an adjacent one) that reuses that exact pool address inherits two different
//   "leftover" byte patterns on the two engines. Fix: reordered to match gen's write timing
//   exactly, gate for gate.
uint32_t OverlayGroundGt3Gt4::emitGt4(const psx::present::EmitMemory &memory,
                                      const tomba::render::ListCall &call,
                                      const ListDepth &depth) {
  uint32_t rec = call.list, count = call.count;
  if (count == 0) {
    return rec;
  }

  const tomba::render::PacketPool packets(memory);
  uint32_t pool = packets.cursor();
  const uint32_t sp = call.sp; // the real frame below it is 8 scratch words, no spills

  for (; count != 0; count--, rec += 44) {
    packets.reserve(pool, tomba::render::kModelGt4.packetBytes);
    const Emitted emitted = gt4Record(memory, rec, pool, sp, depth, Facing::Words);
    if (emitted.bucket) {
      tomba::render::OrderingTable(memory, call.ot)
          .link({.packet = pool, .words = TAG_WORDS_GT4, .bucket = *emitted.bucket});
      const uint32_t packet = pool;
      pool += 52;
      if (!memory.hosted() && ModSettings::solidObjects() && tomba::render::FenceSlab::isFence(memory, rec)) {
        pool =
            sessionOf(&memory.core())
                .fenceSlab.draw(
                    memory, {.record = rec, .packet = packet, .end = pool, .ot = call.ot, .bucket = *emitted.bucket});
      }
    } else if (emitted.sliver) {
      drawSliver(memory, call, rec, pool, depth, true);
    }
    if ((emitted.bucket || emitted.sliver) && ModSettings::seaAndSky()) {
      sessionOf(&memory.core()).shoreWater.note(memory, rec, true);
    }
  }

  packets.setCursor(pool);
  return rec;
}

OverlayGroundGt3Gt4::Emitted OverlayGroundGt3Gt4::gt3Record(const psx::present::EmitMemory &memory,
                                                            uint32_t rec,
                                                            uint32_t pool,
                                                            uint32_t sp,
                                                            const ListDepth &depth,
                                                            Facing facing) {
  Core *const c = &memory.core();
  c->gte().writeData(0, memory.mem_r32(rec + 16)); // VXY0
  uint32_t vz01 = memory.mem_r32(rec + 20);
  c->gte().writeData(2, memory.mem_r32(rec + 24)); // VXY1
  c->gte().writeData(1, vz01);                     // VZ0
  c->gte().writeData(4, memory.mem_r32(rec + 28)); // VXY2
  c->gte().writeData(3, vz01 >> 16);               // VZ1
  c->gte().writeData(5, memory.mem_r32(rec + 32)); // VZ2(lo)|uv2hi(hi)
  uint32_t rgb0_code = memory.mem_r32(rec + 0);
  memory.mem_w32(pool + 4, rgb0_code); // rgb0 -- unconditional
  c->gte().execute(0x4A280030u);       // RTPT

  // uv0/uv1 -- UNCONDITIONAL right after RTPT (gen writes these before ANY gate, including the
  // GTE FLAG check below); see banner.
  uint32_t uv0 = memory.mem_r32(rec + 8), uv1 = memory.mem_r32(rec + 12);
  memory.mem_w32(pool + 12, uv0);
  memory.mem_w32(pool + 24, uv1);

  uint32_t rgb1_src = memory.mem_r32(rec + 4);
  uint32_t flagreg = c->gte().readControl(31);
  memory.mem_w32(SCRATCH_FLAG_TMP, flagreg);
  if ((int32_t)memory.mem_r32(SCRATCH_FLAG_TMP) < 0) {
    return {}; // GTE FLAG error -> drop record
  }

  c->gte().execute(0x4B400006u); // NCLIP (backface / MAC0)
  uint32_t rgb1 = rgb1_src & COL_MASK_GROUND;
  memory.mem_w32(pool + 16, rgb1);
  memory.mem_w32(SCRATCH_FLAG_TMP, c->gte().readData(24)); // MAC0
  const bool front = facing == Facing::Words ? (int32_t)memory.mem_r32(SCRATCH_FLAG_TMP) > 0 : placedArea(*c) > 0.0f;
  if (!front) {
    return {.sliver = facing == Facing::Words && placedArea(*c) > 0.0f}; // backface cull
  }

  memory.storeVertex(pool + 8, c->gte().projected(0));  // SXY0
  memory.storeVertex(pool + 20, c->gte().projected(1)); // SXY1
  memory.storeVertex(pool + 32, c->gte().projected(2)); // SXY2

  // The recovered screen-edge cull, triangle form: OR over the three corners on each axis, the two
  // axes AND-ed, every compare UNSIGNED so a negative projected coordinate fails it. The bound comes
  // from the window the port draws into (see horizontal_visibility_cull.h for the census that
  // established that no guest owner derives one); at 4:3 this is the literal 320/240 it replaced,
  // bit for bit. The vertical half of the bound is a constant because widening OFX at unchanged OFY
  // and H leaves the vertical field of view alone.
  const psx::present::ScreenCull visible = tomba::horizontal_cull::forDrawWindow(c);
  const std::uint32_t sx[3] = {memory.mem_r16(pool + 8), memory.mem_r16(pool + 20), memory.mem_r16(pool + 32)};
  const std::uint32_t sy[3] = {memory.mem_r16(pool + 10), memory.mem_r16(pool + 22), memory.mem_r16(pool + 34)};
  if (!visible.keeps(sx, sy, 3, psx::present::CornerDomain::Packed16)) {
    return {};
  }

  uint32_t rgb2 = (rgb1_src << 4) & COL_MASK_GROUND;
  memory.mem_w32(pool + 28, rgb2); // rgb2 -- LATE, after the on-screen tests (unchanged)

  uint32_t flagbyte = rgb1_src >> 24;
  int32_t z;
  uint32_t mode = flagbyte & 3u;
  if (mode == 1u || mode == 2u) {
    int32_t sz1 = (int32_t)c->gte().readData(17), sz2 = (int32_t)c->gte().readData(18),
            sz3 = (int32_t)c->gte().readData(19);
    // Guest-stack mirror (RE: overlay guest 0x8013FB88 L_8013FD00 vs L_8013FD54) — the ORIGINAL
    // compiler inlined the same sz-minmax computation TWICE at two DIFFERENT dead-scratch stack
    // offsets depending on mode: mode==1 writes to (new sp)+0/4/8, mode==2 writes to (new
    // sp)+12/16/20. A prior draft always used the mode==1 offsets, so mode==2 records never
    // touched (new sp)+12..+23 — the exact f179 SBS residual at 0x801FE924 (task-0 stack, this
    // function's own frame at offset +20). Mirror the REAL offset per CLAUDE.md ("MIRROR THE
    // GUEST STACK... never exclude a slot because it looks like dead scratch").
    const uint32_t base = (mode == 1u) ? (sp - 24 + 0) : (sp - 24 + 12);
    memory.mem_w32(base + 0, sz1);
    memory.mem_w32(base + 4, sz2);
    memory.mem_w32(base + 8, sz3); // real stack mirror
    z = tomba::render::OrderingTable::extremeDepth(mode == 1u || !depth.modeTwoNearest, std::array{sz1, sz2, sz3});
    if (mode == depth.biasedMode) {
      z += kModeBias;
    }
    memory.mem_w32(SCRATCH_OTZ_TMP, z);
  } else {
    c->gte().execute(0x4B58002Du); // AVSZ3
    z = (int32_t)c->gte().readData(7);
    memory.mem_w32(SCRATCH_OTZ_TMP, z);
  }

  int32_t idx = ground_otz_index(z);
  memory.mem_w32(SCRATCH_OTZ_TMP, (uint32_t)idx);
  if (idx < 0) {
    return {};
  }

  // uv2hi (16-bit, high half of rec+32) — a real guest write the guest instruction path performs at this
  // packet slot; see file banner re: the field leaf not currently reproducing it.
  memory.mem_w16(pool + 36, (uint16_t)(memory.mem_r32(rec + 32) >> 16));

  return {.bucket = (uint32_t)idx};
}

OverlayGroundGt3Gt4::Emitted OverlayGroundGt3Gt4::gt4Record(const psx::present::EmitMemory &memory,
                                                            uint32_t rec,
                                                            uint32_t pool,
                                                            uint32_t sp,
                                                            const ListDepth &depth,
                                                            Facing facing) {
  Core *const c = &memory.core();
  c->gte().writeData(0, memory.mem_r32(rec + 20)); // VXY0
  uint32_t vz01 = memory.mem_r32(rec + 24);
  c->gte().writeData(2, memory.mem_r32(rec + 28)); // VXY1
  c->gte().writeData(1, vz01);                     // VZ0
  c->gte().writeData(4, memory.mem_r32(rec + 32)); // VXY2
  c->gte().writeData(3, vz01 >> 16);               // VZ1
  uint32_t vz23 = memory.mem_r32(rec + 36);
  c->gte().writeData(5, vz23); // VZ2

  uint32_t hdr0 = memory.mem_r32(rec + 0);
  memory.mem_w32(pool + 4, hdr0 & COL_MASK_STD); // rgb0, STANDARD mask (differs from GT3's raw + from rgb1-3 below)
  c->gte().execute(0x4A280030u);                 // RTPT (verts 0..2)
  memory.mem_w32(pool + 16, (hdr0 << 4) & COL_MASK_GROUND); // rgb1

  uint32_t rec4 = memory.mem_r32(rec + 4); // rgb2|flag -- loaded EARLY, before any gate

  uint32_t flagreg = c->gte().readControl(31);
  memory.mem_w32(SCRATCH_FLAG_TMP, flagreg);
  if ((int32_t)memory.mem_r32(SCRATCH_FLAG_TMP) < 0) {
    return {};
  }
  c->gte().execute(0x4B400006u); // NCLIP
  uint32_t uv0 = memory.mem_r32(rec + 8);
  memory.mem_w32(pool + 12, uv0); // uv0 -- UNCONDITIONAL right after NCLIP, before the backface gate

  memory.mem_w32(SCRATCH_FLAG_TMP, c->gte().readData(24)); // MAC0
  const bool front = facing == Facing::Words ? (int32_t)memory.mem_r32(SCRATCH_FLAG_TMP) > 0 : placedArea(*c) > 0.0f;
  if (!front) {
    return {.sliver = facing == Facing::Words && placedArea(*c) > 0.0f}; // backface cull
  }

  memory.storeVertex(pool + 8, c->gte().projected(0));  // SXY0
  memory.storeVertex(pool + 20, c->gte().projected(1)); // SXY1
  memory.storeVertex(pool + 32, c->gte().projected(2)); // SXY2

  c->gte().writeData(0, memory.mem_r32(rec + 40)); // VXY3
  c->gte().writeData(1, vz23 >> 16);               // VZ3

  memory.mem_w32(pool + 28, rec4 & COL_MASK_GROUND);        // rgb2
  c->gte().execute(0x4A180001u);                            // RTPS (4th point)
  memory.mem_w32(pool + 40, (rec4 << 4) & COL_MASK_GROUND); // rgb3
  uint32_t uv1 = memory.mem_r32(rec + 12);
  memory.mem_w32(pool + 24, uv1); // uv1

  uint32_t flagreg2 = c->gte().readControl(31);
  memory.mem_w32(SCRATCH_FLAG_TMP, flagreg2);
  if ((int32_t)memory.mem_r32(SCRATCH_FLAG_TMP) < 0) {
    return {};
  }
  memory.storeVertex(pool + 44, c->gte().projected(2)); // SXY3

  // The same recovered predicate in its quad form: four corners, OR over corners per axis, the axes
  // AND-ed, compares unsigned. Bound from the draw window, not a literal — see the triangle site
  // above and horizontal_visibility_cull.h for why that is the same decision at 4:3.
  const psx::present::ScreenCull visible = tomba::horizontal_cull::forDrawWindow(c);
  const std::uint32_t sx[4] = {
      memory.mem_r16(pool + 8), memory.mem_r16(pool + 20), memory.mem_r16(pool + 32), memory.mem_r16(pool + 44)};
  const std::uint32_t sy[4] = {
      memory.mem_r16(pool + 10), memory.mem_r16(pool + 22), memory.mem_r16(pool + 34), memory.mem_r16(pool + 46)};
  if (!visible.keeps(sx, sy, 4, psx::present::CornerDomain::Packed16)) {
    return {};
  }

  uint32_t flagbyte = rec4 >> 24;
  int32_t z;
  uint32_t mode = flagbyte & 3u;
  if (mode == 1u || mode == 2u) {
    int32_t sz1 = (int32_t)c->gte().readData(16), sz2 = (int32_t)c->gte().readData(17),
            sz3 = (int32_t)c->gte().readData(18), sz4 = (int32_t)c->gte().readData(19);
    // Guest-stack mirror (RE: overlay guest 0x8013FE58, same duplicated-inline shape as gt3 above) —
    // mode==1 writes to (new sp)+0/4/8/12, mode==2 writes to (new sp)+16/20/24/28. A prior draft
    // always used the mode==1 offsets; mirror the real per-mode offset (CLAUDE.md "MIRROR THE
    // GUEST STACK").
    const uint32_t base = (mode == 1u) ? (sp - 32 + 0) : (sp - 32 + 16);
    memory.mem_w32(base + 0, sz1);
    memory.mem_w32(base + 4, sz2);
    memory.mem_w32(base + 8, sz3);
    memory.mem_w32(base + 12, sz4); // real stack mirror
    z = tomba::render::OrderingTable::extremeDepth(mode == 1u || !depth.modeTwoNearest, std::array{sz1, sz2, sz3, sz4});
    if (mode == depth.biasedMode) {
      z += kModeBias;
    }
    memory.mem_w32(SCRATCH_OTZ_TMP, z);
  } else {
    c->gte().execute(0x4B68002Eu); // AVSZ4
    z = (int32_t)c->gte().readData(7);
    memory.mem_w32(SCRATCH_OTZ_TMP, z);
  }

  int32_t idx = ground_otz_index(z);
  memory.mem_w32(SCRATCH_OTZ_TMP, (uint32_t)idx);
  if (idx < 0) {
    return {};
  }

  // uv2/uv3 -- LATEST: only once the record has cleared every gate including this OTZ range
  // check (matches gen's placement immediately before the OT-link below).
  uint32_t uv23 = memory.mem_r32(rec + 16);
  memory.mem_w32(pool + 36, uv23);       // uv2 (lo half)
  memory.mem_w32(pool + 48, uv23 >> 16); // uv3 (hi half)

  return {.bucket = (uint32_t)idx};
}

void OverlayGroundGt3Gt4::drawSliver(const psx::present::EmitMemory &memory,
                                     const tomba::render::ListCall &call,
                                     uint32_t rec,
                                     uint32_t pool,
                                     const ListDepth &depth,
                                     bool quad) {
  Core &core = memory.core();
  const uint32_t words = quad ? TAG_WORDS_GT4 : TAG_WORDS_GT3;
  const uint32_t frame = quad ? 32u : 24u;
  psx::present::HostMemory host;
  host.zero(pool, (words + 1u) * 4u);
  host.zero(SCRATCH_FLAG_TMP, 8u);
  host.zero(call.sp - frame, frame);
  const psx::present::EmitMemory hosted(core, host);
  const GteRawState gte = core.gte().saveRaw();
  const Emitted placed = quad ? gt4Record(hosted, rec, pool, call.sp, depth, Facing::Places)
                              : gt3Record(hosted, rec, pool, call.sp, depth, Facing::Places);
  core.gte().restoreRaw(gte);
  if (!placed.bucket) {
    return;
  }
  std::array<uint32_t, TAG_WORDS_GT4> body{};
  std::array<psx::gte::WordPlace, TAG_WORDS_GT4> places{};
  hosted.readWords(pool + 4u, std::span(body).first(words));
  hosted.readPlaces(pool + 4u, std::span(places).first(words));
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

  // Real 40-byte guest stack frame (RE: authenticated executable/overlay evidence overlay guest 0x801401B8:
  // `addiu sp,-40; sw ra,36(sp); sw r20,32(sp); sw r19,28(sp); sw r18,24(sp); sw r17,20(sp);
  // sw r16,16(sp)`) — six LIVE incoming register spills. Mirrored per CLAUDE.md ("MIRROR THE
  // GUEST STACK... never revert/exclude a leaf because it pushes a frame"): this function's own
  // body never needs r16..r20/ra as WORKING registers mid-call (its locals below are host C++
  // values; nothing else runs mid-call to observe a different value), so the mirror is exactly
  // the simple wrapFrame idiom (cull.cpp): spill the caller's live values, run, restore, ascend.
  uint32_t save16 = c->r[16], save17 = c->r[17], save18 = c->r[18];
  uint32_t save19 = c->r[19], save20 = c->r[20], saveRa = c->r[31];
  c->r[29] -= 40;
  c->mem_w32(c->r[29] + 36, saveRa);
  c->mem_w32(c->r[29] + 32, save20);
  c->mem_w32(c->r[29] + 28, save19);
  c->mem_w32(c->r[29] + 24, save18);
  c->mem_w32(c->r[29] + 20, save17);
  c->mem_w32(c->r[29] + 16, save16);

  uint8_t count = c->mem_r8(list + 6);
  uint32_t idxCursor = list + 16;
  uint32_t idxEnd = idxCursor + (uint32_t)count * 2;

  uint32_t otBase = tomba::render::OrderingTable::active(*c).base();
  uint32_t table = c->mem_r32(list + 12);

  // An empty list returns before the camera load and leaves CR0-7 as the caller had them.
  if (count != 0) {
    for (int i = 0; i < 8; i++) {
      c->gte().writeControl((uint32_t)i, c->mem_r32(CAMERA_GTE_CTRL + (uint32_t)i * 4));
    }
  }

  while (idxCursor < idxEnd) {
    uint16_t idx = c->mem_r16(idxCursor);
    idxCursor += 2;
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
    leaf(c, false, kA00.gt3);
    recBase = c->r[2];

    c->r[4] = recBase;
    c->r[5] = otBase;
    c->r[6] = (counts >> 16) & 0xFFu;
    leaf(c, true, kA00.gt4);
  }

  c->r[31] = c->mem_r32(c->r[29] + 36);
  c->r[20] = c->mem_r32(c->r[29] + 32);
  c->r[19] = c->mem_r32(c->r[29] + 28);
  c->r[18] = c->mem_r32(c->r[29] + 24);
  c->r[17] = c->mem_r32(c->r[29] + 20);
  c->r[16] = c->mem_r32(c->r[29] + 16);
  c->r[29] += 40;
}

void OverlayGroundGt3Gt4::leaf(Core *c, bool quad, const ListDepth &depth) {
  const tomba::render::ListCall call = tomba::render::ListCall::fromRegisters(*c);
  c->r[2] = quad ? emitGt4(*c, call, depth) : emitGt3(*c, call, depth);
}

namespace {

template <bool Quad, const OverlayGroundGt3Gt4::Variant &Data> void emitAt(Core *c) {
  OverlayGroundGt3Gt4::leaf(c, Quad, Quad ? Data.gt4 : Data.gt3);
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
    uint32_t xy, z, rgb;
  };
  const auto corner = [&](const At &at) {
    const auto [x, y] = xy(at.xy);
    return RecordCorner{x, y, (int16_t)memory.mem_r16(at.z), at.rgb};
  };
  const uint32_t head = memory.mem_r32(rec + 0u);
  const uint32_t second = memory.mem_r32(rec + 4u);
  Record out{.clut = memory.mem_r16(rec + 10u), .texPage = memory.mem_r16(rec + 14u), .corners = quad ? 4 : 3};
  if (quad) {
    out.corner = {corner({.xy = rec + 20u, .z = rec + 24u, .rgb = head & COL_MASK_GROUND}),
                  corner({.xy = rec + 28u, .z = rec + 26u, .rgb = (head << 4u) & COL_MASK_GROUND}),
                  corner({.xy = rec + 32u, .z = rec + 36u, .rgb = second & COL_MASK_GROUND}),
                  corner({.xy = rec + 40u, .z = rec + 38u, .rgb = (second << 4u) & COL_MASK_GROUND})};
  } else {
    out.corner = {corner({.xy = rec + 16u, .z = rec + 20u, .rgb = head & 0x00FFFFFFu}),
                  corner({.xy = rec + 24u, .z = rec + 22u, .rgb = second & COL_MASK_GROUND}),
                  corner({.xy = rec + 28u, .z = rec + 32u, .rgb = (second << 4u) & COL_MASK_GROUND}),
                  {}};
  }
  return out;
}

void OverlayGroundGt3Gt4::markDepth(Core &core) {
  // The leaves run inside entityLoop, so its entry is their vertices' site; depth is SZ.
  core.depthTest.mark(kEntityLoop, psx::present::DepthOrder::Polygon, kBucketDepth);
}

} // namespace tomba

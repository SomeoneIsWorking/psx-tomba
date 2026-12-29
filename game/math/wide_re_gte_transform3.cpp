// game/math/wide_re_gte_transform3.cpp — WIDE-RE DRAFT native ownership of 0x80084250 (FUN_80084250),
// a GTE 3-vertex rotate-and-pack utility that sits immediately after the owned Math cluster (game/math/
// gte_math.{h,cpp}: matMul=0x80084110, applyMatlv=0x80084220 end ~0x8008424C, applyMatrixLV=
// 0x80084470).
//
// RE-VERIFIED + WIRED 2026-07-29. It had sat here since the wide-RE pass as an UNWIRED, UNVERIFIED,
// hand-transliterated draft with nothing calling it, while the guest function it mirrors took 19,767
// substrate dispatches per 6000 frames of the retired recording seesaw-weight. Per claim C020 (a banked
// draft can be confidently wrong in a way its own banner denies) every line was re-diffed against
// authenticated executable/overlay evidence guest 0x80084250 before wiring: all three vertex input blocks, the
// pipelined "read the PREVIOUS vertex's IR before writing the next vertex's data" ordering, all five output packings
// and the v0 = a0 return. This one was FAITHFUL — unlike libgpuSetDrawMode's draft, which the same check caught using
// the wrong argument register. abi_extract confirms frame_size 0, so there is no guest stack frame to mirror.
//
// Shape (MEDIUM confidence — register-flow is exact, source-struct field ROLES are inferred from
// operand width/shift patterns only, never confirmed against a live dump):
//   a0 (r4) = a 5-word (20 B) buffer that is BOTH the input rotation matrix (read at entry, loaded
//     into GTE CR0-4 via Gte::writeControl, CR-packed layout matching Math::matMul/rotmat's outPtr
//     format) AND the output buffer — its own 5 words get OVERWRITTEN in place with the packed
//     per-vertex transform results before return (same address used for both reads-at-entry and
//     writes-at-exit; verified from the guest-visible behavior, not a guess).
//   a1 (r5) = a 20-byte, 3-vertex SoA source array, inferred layout (u16 unless noted):
//       +0 X0, +2 X1, +4 X2 (low16 of the word @+4), +6 Y0 (high16 of the word @+4),
//       +8 Y1 (low16 of the word @+8), +10 Y2 (high16 of the word @+8),
//       +12 VZ0 (s32, already GTE-VZ-packed — copied to gte data reg 1 verbatim),
//       +14 Z1 (s16, sign-extended by this function before use),
//       +16 VZ2 (s32, already GTE-VZ-packed — copied verbatim, like VZ0).
//     (Word @+4 packs X2 low / Y0 high; word @+8 packs Y1 low / Y2 high — confirmed by two DISTINCT
//     reads of the SAME source word with different mask/shift per vertex, not two separate fields.)
//
// Algorithm: Gte::writeControl(0..4) load the rotation matrix from a0. Then for each of the 3 vertices,
// write GTE data regs 0/1 (VXY/VZ) from the a1 fields above and run RTPS (GTE command 0x4A486012 — the
// 6-bit COP2 function code for perspective-transform-single, matching the doc's "GTE ops actually
// used: RTPS/RTPT"). BEFORE writing each NEXT vertex's data (not after — this is a genuine
// pipelining quirk of the guest code, transcribed as-is), the PREVIOUS vertex's transformed IR1/2/3
// (GTE data regs 9/10/11) are read back and held. After all 3 RTPS calls, the 9 held IR values (3
// per vertex) are packed pairwise into 4 output words (hi16=one vertex's component, lo16=another's)
// plus vertex2's IR3 written whole — the exact interleaving the guest-visible behavior performs, preserved 1:1
// below. Output written back into a0[0..16] (in place).
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "game.h"
#include "gte_transform3.h"
#include <stdint.h>

namespace tomba {

void GteTransform3::rotate3AndPackIr(Core *c) {
  uint32_t mat = c->r[4]; // in/out matrix buffer (a0)
  uint32_t src = c->r[5]; // 3-vertex source array (a1)

  c->gte().writeControl(0, c->mem_r32(mat + 0));
  c->gte().writeControl(1, c->mem_r32(mat + 4));
  c->gte().writeControl(2, c->mem_r32(mat + 8));
  c->gte().writeControl(3, c->mem_r32(mat + 12));
  c->gte().writeControl(4, c->mem_r32(mat + 16));

  // --- vertex 0 ---
  uint32_t vxy0 = (uint32_t)c->mem_r16(src + 0);     // X0, zero-extended
  uint32_t y0hi = c->mem_r32(src + 4) & 0xFFFF0000u; // Y0 packed in the high 16 of word@+4
  vxy0 |= y0hi;
  uint32_t vz0 = c->mem_r32(src + 12); // already GTE-VZ-packed
  c->gte().writeData(0, vxy0);
  c->gte().writeData(1, vz0);
  c->gte().execute(0x4A486012u); // RTPS vertex0

  // --- vertex 1 (reads vertex0's IR1/2/3 BEFORE writing vertex1's data — pipelined as in the guest-visible behavior)
  // ---
  uint32_t vxy1 = (uint32_t)c->mem_r16(src + 2); // X1, zero-extended
  uint32_t y1lo =
      (c->mem_r32(src + 8) << 16); // Y1 packed in the LOW 16 of word@+8, shifted to hi16 here (matches gen: r9<<16)
  vxy1 |= y1lo;
  int32_t vz1 = c->mem_r16s(src + 14); // Z1, sign-extended s16 -> s32
  uint32_t ir1_v0 = c->gte().readData(9);
  uint32_t ir2_v0 = c->gte().readData(10);
  uint32_t ir3_v0 = c->gte().readData(11);
  c->gte().writeData(0, vxy1);
  c->gte().writeData(1, (uint32_t)vz1);
  c->gte().execute(0x4A486012u); // RTPS vertex1

  // --- vertex 2 (reads vertex1's IR1/2/3 BEFORE writing vertex2's data) ---
  uint32_t vxy2 = (uint32_t)c->mem_r16(src + 4);     // "X2" = low16 of the SAME word@+4 vertex0 read as Y0's high16
  uint32_t y2hi = c->mem_r32(src + 8) & 0xFFFF0000u; // Y2 = high16 of the SAME word@+8 vertex1 read as Y1's low16
  vxy2 |= y2hi;
  uint32_t vz2 = c->mem_r32(src + 16); // already GTE-VZ-packed
  uint32_t ir1_v1 = c->gte().readData(9);
  uint32_t ir2_v1 = c->gte().readData(10);
  uint32_t ir3_v1 = c->gte().readData(11);
  c->gte().writeData(0, vxy2);
  c->gte().writeData(1, vz2);
  c->gte().execute(0x4A486012u); // RTPS vertex2

  // --- pack results back into mat[0..16] (in place) ---
  uint32_t out0 = (ir1_v0 & 0xFFFFu) | (ir1_v1 << 16);
  c->mem_w32(mat + 0, out0);

  uint32_t out12 = (ir3_v0 & 0xFFFFu) | (ir3_v1 << 16);
  c->mem_w32(mat + 12, out12);

  uint32_t ir1_v2 = c->gte().readData(9);
  uint32_t ir2_v2 = c->gte().readData(10);
  uint32_t out4 = (ir1_v2 & 0xFFFFu) | (ir2_v0 << 16);
  c->mem_w32(mat + 4, out4);

  uint32_t out8 = (ir2_v1 & 0xFFFFu) | (ir2_v2 << 16);
  c->mem_w32(mat + 8, out8);

  c->mem_w32(mat + 16, c->gte().readData(11)); // vertex2's IR3, whole word, unpacked

  c->r[2] = mat; // return value = the same buffer pointer (a0)
}

void GteTransform3::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(0x80084250u, "&GteTransform3::rotate3AndPackIr", &GteTransform3::rotate3AndPackIr);
}

} // namespace tomba

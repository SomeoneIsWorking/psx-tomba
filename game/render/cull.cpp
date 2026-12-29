// game/render/cull.cpp — PC-native visibility CULL / LOD subsystem. See cull.h.
#include "cull.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "game.h"
#include "wide_window.h"

#include <cmath>
#include <lucent/log.h> // `cullpush` push-time submission census (kanban #77)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace tomba {

uint32_t eng_isqrt16(uint32_t);

// The guest cull FUN_8007712c (RE'd from the disasm: tools/disas.py 0x8007712c → jump table at
// 0x80016cc0, 5 state handlers) culls each object by TWO tests, both reproduced natively below:
//   (1) DISTANCE: dist = isqrt(dx²+dy²+dz²) (object-to-camera). Each handler early-returns culled if
//       dist < ~512 (near) and if dist >= a per-state FAR limit (~0x1001..0x1C01, i.e. 4097..7169).
//   (2) FOV CONE: depth = forward·(dx,dy,dz) [forward = 0x1f8000e8/ea/ec], den = dist*4 (=(dist*4096)>>10);
//       object is kept iff depth/den >= a per-state threshold (the constants 848/856/868/872/880 seen in
//       the handlers — depth/(dist*4) ≈ cos·1024, so ~848 ≈ a ±34° half-cone). The cone covers the 4:3
//       frustum only, so a wide canvas widens it by the side edge's ratio (wideConeThreshold).

// ---- PC-native reimplementation of the guest cull body FUN_8007712c ------------------------
// Owns the per-object visibility decision (the per-object CULL/LOD engine system) PC-native instead
// of running the guest instruction path through the interpreter (it was ~11.2% of hot interp time; the override
// above only WRAPPED it via original guest-body call, so the MIPS body still ran every call). RE'd from the
// disasm (tools/disas.py 0x8007712c → jump table 0x80016cc0, 5 state handlers + a typed sub-dispatch
// in state 0). Decision logic, byte-exact:
//   dist = isqrt16(dx²+dy²+dz²)            (FUN_80077FB0 = ov_isqrt → eng_isqrt16, bit-exact leaf)
//   fwd  = forward vector @0x1f8000e8/ea/ec (s16, scratchpad)
//   if mode byte @0x800bf870 == 4: state @0x1f800084 := 2
//   state = @0x1f800084;  state>=5 → always KEEP
//   else per-state {near, far, fovthr}: KEEP iff near<=dist<far AND (fwd·d)/(dist*4) >= fovthr
//     (the cone quotient is MIPS signed `div`, truncating toward zero — C `/` matches).
//   state 0 sub-dispatches on object type @+0xc: t4→{512,7169,856} t2/9→{512,5121,880}
//     t5→{512,6657,872} other→{512,6145,872};  s1={512,7169,856} s2={768,4097,880}
//     s3={512,4097,848} s4={1024,6657,872}.
// Side effects (the content/render interface — these MUST match): clears the visible flag @obj+1 to 0
// at entry; on KEEP sets it to 1 and, when @0x1f800080==0, pushes the object pointer onto one of three
// type-keyed render queues (stacks growing downward): t2/9→A(ptr 0x1f80013c,cnt 0x1f800144,cap24)
// t4→B(0x1f800148/0x1f800150,cap40) t5→C(0x1f800154/0x1f80015c,cap28). Returns v0 = visible flag.

static const uint32_t CULL_QPTR[3] = {0x1f80013cu, 0x1f800148u, 0x1f800154u};
static const uint32_t CULL_QCNT[3] = {0x1f800144u, 0x1f800150u, 0x1f80015cu};
static const int CULL_QCAP[3] = {24, 40, 28};

int Cull::wideConeThreshold(int threshold) const {
  const int margin = wide_window::marginColumns(core);
  if (margin == 0) {
    return threshold;
  }
  // The side edge sets the reach; a diagonal ratio falls short of it.
  const double halfWidth = wide_window::kGuestWidth / 2.0;
  const double grow = (halfWidth + margin) / halfWidth;
  const double cosine = threshold / 1024.0;
  const double tangent = std::sqrt(1.0 - cosine * cosine) / cosine * grow;
  return static_cast<int>(1024.0 / std::sqrt(1.0 + tangent * tangent));
}

int Cull::farLimit(int retail) {
  return static_cast<int>(ModSettings::drawDistance().scale(retail));
}

namespace {
constexpr uint32_t kCameraX = 0x1F8000D2u;
constexpr uint32_t kCameraZ = 0x1F8000DAu;

constexpr uint8_t kColliderClass = 4;
constexpr uint8_t kPropClass = 5;
constexpr uint32_t kHandler = 0x1Cu;
constexpr uint32_t kContact = 0x29u; // set by the collision pass: the object stands on another

uint64_t placeOf(Core *c, uint32_t obj) {
  return static_cast<uint64_t>(c->mem_r16(obj + 0x2Eu)) | (static_cast<uint64_t>(c->mem_r16(obj + 0x32u)) << 16) |
         (static_cast<uint64_t>(c->mem_r16(obj + 0x36u)) << 32);
}
} // namespace

// Pure (read-only) cull decision — reproduces FUN_8007712c's control flow without committing writes.
Cull::Decision Cull::decide() {
  Core *c = core;
  uint32_t obj = c->r[4];
  int32_t dx = (int16_t)c->r[5], dy = (int16_t)c->r[6], dz = (int16_t)c->r[7];    // pos - camera
  uint32_t sum = (uint32_t)(dx * dx) + (uint32_t)(dy * dy) + (uint32_t)(dz * dz); // addu-wrap, matches MIPS
  uint32_t dist = eng_isqrt16(sum) & 0xffffu;
  int32_t fx = c->mem_r16s(0x1F8000E8u), fy = c->mem_r16s(0x1F8000EAu), fz = c->mem_r16s(0x1F8000ECu);
  Decision R = {0, 0, 0, false, false, false};
  uint32_t state;
  if (c->mem_r8(0x800BF870u) == 4) {
    R.wrote_state2 = 1;
    state = 2;
  } else {
    state = c->mem_r32(0x1F800084u);
  }
  if (state >= 5) {
    R.kept = 1;
  } else {
    int nr, fr, thr;
    uint32_t t = c->mem_r8(obj + 0x0c);
    switch (state) {
    case 0:
      if (t == 4) {
        nr = 512;
        fr = 7169;
        thr = 856;
      } else if (t == 2 || t == 9) {
        nr = 512;
        fr = 5121;
        thr = 880;
      } else if (t == 5) {
        nr = 512;
        fr = 6657;
        thr = 872;
      } else {
        nr = 512;
        fr = 6145;
        thr = 872;
      }
      break;
    case 1:
      nr = 512;
      fr = 7169;
      thr = 856;
      break;
    case 2:
      nr = 768;
      fr = 4097;
      thr = 880;
      break;
    case 3:
      nr = 512;
      fr = 4097;
      thr = 848;
      break;
    default:
      nr = 1024;
      fr = 6657;
      thr = 872;
      break; // state 4
    }
    if ((int)dist < nr || (int)dist >= farLimit(fr)) {
      R.kept = 0;
      R.outside = (int)dist < nr;
    } else {
      int32_t depth = (int32_t)((uint32_t)(fx * dx) + (uint32_t)(fy * dy) + (uint32_t)(fz * dz)); // addu-wrap
      int32_t den = (int32_t)((dist * 4096u) >> 10); // = dist*4 (>0 since dist>=near>=512)
      int32_t q = depth / den;                       // signed trunc-toward-zero, matches MIPS div
      R.kept = (q >= wideConeThreshold(thr)) ? 1 : 0;
      R.outside = R.kept == 0;
      // Past retail's reach an object is drawn only over ground the draw distance draws too.
      if (R.kept != 0 && (int)dist >= fr &&
          !eng(c).groundFootprint.drawn(c, c->mem_r16s(kCameraX) + dx, c->mem_r16s(kCameraZ) + dz)) {
        R.kept = 0;
      }
      R.widened = R.kept != 0 && ((int)dist >= fr || q < thr);
      R.pastReach = R.kept != 0 && (int)dist >= fr;
    }
  }
  if (R.kept && c->mem_r32(0x1F800080u) == 0) {
    uint32_t t = c->mem_r8(obj + 0x0c);
    if (t == 4) {
      R.queue = 2;
    } else if (t == 2 || t == 9) {
      R.queue = 1;
    } else if (t == 5) {
      R.queue = 3;
    }
  }
  return R;
}

// Cull::performBaseCull — byte-exact PC-native FUN_8007712C body. The public
// entry Actor::boundsCull dispatches to (replaces the last typed runtime address dispatch(0x8007712C) in the cull
// chain). Taxi input in r[4]/r[5]/r[6]/r[7], side effects on obj[+1] + per-class
// render-list push, return in r[2]. Was the file-scope `cull_native_body` helper.
void Cull::performBaseCull() {
  Core *c = core;
  uint32_t obj = c->r[4];
  Decision R = decide();
  submitLogRoll(); // kanban #77 census, host-side only
  if (mWidenedTaken) {
    for (std::vector<uint32_t> &queue : mWidened) {
      queue.clear();
    }
    for (std::vector<uint32_t> &queue : mInReach) {
      queue.clear();
    }
    for (std::vector<uint32_t> &queue : mRefused) {
      queue.clear();
    }
    for (std::vector<Held> &queue : mHeld) {
      queue.clear();
    }
    mOutsideView.clear();
    mWidenedTaken = false;
    mInReachTaken = false;
  }
  const uint8_t contact = c->mem_r8(obj + kContact);
  mSubmit.culled++;
  c->mem_w8(obj + 1, 0); // prologue `sb zero,1(s3)`
  if (R.wrote_state2) {
    c->mem_w32(0x1F800084u, 2);
  }
  if (!R.kept) {
    if (R.outside) {
      mOutsideView.push_back(obj);
    }
    c->r[2] = 0;
    return;
  }
  if (R.queue != 0 && R.pastReach && holds(obj)) {
    mHeld.at(R.queue - 1).push_back({.obj = obj, .contact = contact});
    c->r[2] = 0;
    return;
  }
  simulated(obj);
  c->mem_w8(obj + 1, 1);
  c->r[2] = 1;
  mSubmit.kept++;
  if (R.queue == 0) {
    return;
  }
  if (R.widened && R.pastReach) {
    mWidened.at(R.queue - 1).push_back(obj);
  } else if (R.widened && !mInReachTaken) {
    mInReach.at(R.queue - 1).push_back(obj);
  } else {
    pushOrKeep(obj, R.queue - 1);
  }
}

// A prop (class 5) is held once its simulation built a pose; an actor (classes 2 and 9) goes on moving in the
// distance unless it rests on another object.
bool Cull::holds(uint32_t obj) {
  Core *c = core;
  const uint8_t objClass = c->mem_r8(obj + 0x0C);
  if (objClass == kColliderClass || (objClass != kPropClass && c->mem_r8(obj + kContact) == 0)) {
    return false;
  }
  const auto found = mPosed.find(obj);
  if (found == mPosed.end() || found->second.handler != c->mem_r32(obj + kHandler)) {
    return false;
  }
  Posed &posed = found->second;
  const uint64_t place = placeOf(c, obj);
  if (posed.held && posed.place != place) {
    return false; // moved while held: another object took the node
  }
  posed.held = true;
  posed.place = place;
  return true;
}

void Cull::simulated(uint32_t obj) {
  mPosed[obj] = {.handler = core->mem_r32(obj + kHandler), .place = 0, .held = false};
}

void Cull::pushOrKeep(uint32_t obj, int queue) {
  if (!push(obj, queue)) {
    mRefused.at(queue).push_back(obj);
  }
}

// The guest's queue push: a stack growing downward, refused at the cap.
bool Cull::push(uint32_t obj, int queue) {
  Core *c = core;
  const int32_t cnt = c->mem_r16s(CULL_QCNT[queue]);
  const bool accepted = cnt < CULL_QCAP[queue];
  if (accepted) {
    const uint32_t ptr = c->mem_r32(CULL_QPTR[queue]);
    c->mem_w32(CULL_QPTR[queue], ptr - 4);
    c->mem_w32(ptr - 4, obj);
    c->mem_w16(CULL_QCNT[queue], (uint16_t)(cnt + 1));
  }
  noteQueuePush(obj, queue + 1, accepted);
  return accepted;
}

// Push-time submission census (cullpush); the queues are drained before present. Host memory only.
void Cull::noteQueuePush(uint32_t obj, int queue, bool accepted) {
  Core *c = core;
  mSubmit.routed++;
  if (!accepted) {
    mSubmit.capRejected++;
  }
  if (mSubmit.n >= SUBMIT_CAP) {
    mSubmit.overflow++;
    return;
  }
  mSubmit.entry[mSubmit.n++] =
      QueueSubmission{obj, (uint8_t)queue, c->mem_r8(obj + 0xC), c->mem_r8(obj + 0xB), accepted};
}

void Cull::appendInReach() {
  if (mInReachTaken) {
    return;
  }
  mInReachTaken = true;
  // No collision pass sees a held object, so the last answer stands for the tick that simulates it again.
  for (const std::vector<Held> &queue : mHeld) {
    for (const Held &held : queue) {
      if (core->mem_r8(held.obj) != 0) {
        core->mem_w8(held.obj + kContact, held.contact);
      }
    }
  }
  for (int queue = 0; queue < 3; queue++) {
    for (const uint32_t obj : mInReach.at(queue)) {
      pushOrKeep(obj, queue);
    }
  }
}

void Cull::appendWidened(int queue) {
  mWidenedTaken = true;
  mPastQueue.at(queue) = mRefused.at(queue);
  const auto append = [this, queue](uint32_t obj) {
    if (!push(obj, queue)) {
      mPastQueue.at(queue).push_back(obj);
    }
  };
  if (!mInReachTaken) {
    for (const uint32_t obj : mInReach.at(queue)) {
      append(obj);
    }
  }
  for (const uint32_t obj : mWidened.at(queue)) {
    append(obj);
  }
  for (const Held &held : mHeld.at(queue)) {
    if (core->mem_r8(held.obj) != 0) { // its handler may have freed it
      core->mem_w8(held.obj + 1, 1);
      append(held.obj);
    }
  }
}

void Cull::submitLogRoll() {
  Core *c = core;
  const int f = c->game->display.frame();
  if (f == mSubmit.frame) {
    return;
  }
  if (mSubmit.frame >= 0) {
    submitLogFlush(mSubmit);
  }
  mSubmit = SubmitLog{};
  mSubmit.frame = f;
}

// The census. Its NEGATIVE carries its denominator on purpose: a frame in which nothing was pushed
// still prints how many objects the cull looked at and how many it kept, so "no pushes" can never be
// confused with "the cull never ran".
void Cull::submitLogFlush(const SubmitLog &log) const {
  if (log.culled == 0 && log.routed == 0) {
    lucent::debug("cullpush",
                  "f{} neither the cull nor any manual enqueue ran this frame — NOTHING "
                  "was measured, this is not evidence that nothing was submitted",
                  log.frame);
    return;
  }
  lucent::debug("cullpush",
                "f{} culled={} kept={} routedToAQueue={} capRejected={} recorded={} "
                "overflow={}",
                log.frame,
                log.culled,
                log.kept,
                log.routed,
                log.capRejected,
                log.n,
                log.overflow);
  for (int i = 0; i < log.n; i++) {
    const QueueSubmission &e = log.entry[i];
    lucent::debug("cullpush",
                  "f{}   push node={:08X} class={} type={} accepted={}",
                  log.frame,
                  e.node,
                  e.objClass,
                  e.type,
                  e.accepted ? 1 : 0);
  }
}

// FUN_8002B278 — standalone view-CONE cull (3.9% field hot). a0 = node. The multiply-form of the same
// cone test as FUN_8007712C with fixed params {near=512, far=7169, thr≡856}: compute the camera-relative
// distance dist = isqrt16(dx²+dy²+dz²) (dx = node->h[0x2C/2E/30] − cam@scratchpad 0x1F8000D2/D6/DA), reject
// (return 0) if dist<512 or dist>=7169, else keep iff fwd·d >= dist*4*856 (fwd @0x1F8000E8/EA/EC; the
// no-divide form of 8007712C's depth/(dist*4) >= 856, widened like it). On keep, set the visible flag node[1]=1
// and return 1; on reject, return 0 and leave node[1] untouched. Pure leaf (only calls the owned isqrt).
namespace {
constexpr uint32_t kConeNear = 512;
constexpr uint32_t kConeFar = 7169;
constexpr int kConeThreshold = 856;
} // namespace

int Cull::coneCullBody(int commit) {
  Core *c = core;
  uint32_t node = c->r[4];
  int32_t dx = c->mem_r16s(node + 0x2C) - c->mem_r16s(kCameraX);
  int32_t dy = c->mem_r16s(node + 0x2E) - c->mem_r16s(0x1F8000D6u);
  int32_t dz = c->mem_r16s(node + 0x30) - c->mem_r16s(kCameraZ);
  uint32_t sum = (uint32_t)(dx * dx) + (uint32_t)(dy * dy) + (uint32_t)(dz * dz); // addu-wrap, matches MIPS
  uint32_t dist = eng_isqrt16(sum) & 0xffffu;
  int32_t fx = c->mem_r16s(0x1F8000E8u), fy = c->mem_r16s(0x1F8000EAu), fz = c->mem_r16s(0x1F8000ECu);
  if (dist < kConeNear || (int)dist >= farLimit(kConeFar)) {
    return 0;
  }
  int32_t dot = (int32_t)((uint32_t)(fx * dx) + (uint32_t)(fy * dy) + (uint32_t)(fz * dz)); // addu-wrap
  if (dot < (int32_t)(dist * 4u * static_cast<uint32_t>(wideConeThreshold(kConeThreshold)))) {
    return 0;
  }
  if ((int)dist >= (int)kConeFar &&
      !eng(c).groundFootprint.drawn(c, c->mem_r16s(node + 0x2C), c->mem_r16s(node + 0x30))) {
    return 0;
  }
  if (commit) {
    c->mem_w8(node + 1, 1);
  }
  return 1;
}
void Cull::coneCull2b278() {
  Core *c = core;
  c->r[2] = (uint32_t)coneCullBody(1);
}

// Cull::enqueueVisibleClass4 — PC-native FUN_80077EBC body. Manual push of `obj` onto the class-4
// render list (list ptr @ CULL_QPTR[1] = 0x1F800148, counter @ CULL_QCNT[1] = 0x1F800150, cap 40).
// Byte-exact match to the guest body's slti-40 gate + list-ptr decrement + write + counter bump.
uint32_t Cull::enqueueVisibleClass4(uint32_t obj) {
  Core *c = core;
  submitLogRoll();
  int32_t cnt = c->mem_r16s(CULL_QCNT[1]);
  if (cnt >= CULL_QCAP[1]) {
    noteQueuePush(obj, 2, false);
    return 0;
  } // list full — v0 = 0 (matches guest instruction path)
  noteQueuePush(obj, 2, true);
  uint32_t ptr = c->mem_r32(CULL_QPTR[1]);
  c->mem_w32(CULL_QPTR[1], ptr - 4);
  c->mem_w32(ptr - 4, obj);
  uint32_t newCnt = (uint32_t)cnt + 1u;
  c->mem_w16(CULL_QCNT[1], (uint16_t)newCnt);
  return newCnt;
}

// Cull::enqueueByClass — PC-native FUN_8007703C body. Class-keyed queue dispatcher: reads obj[+0xC]
// and routes to the matching queue push (A for classes 2/9, B for class 4, C for class 5). Sets
// obj[+1] = 1 (visible marker) unconditionally before the dispatch (matches the guest instruction path's
// unconditional `sb v0, 1(a2)` right after the prologue, before the switch on obj[+0xC]). RE'd
// verbatim from disas 0x8007703C..0x80077128.
uint32_t Cull::enqueueByClass(uint32_t obj) {
  Core *c = core;
  c->mem_w8(obj + 1, 1); // 0x8007703C..48: always mark visible
  uint8_t cls = c->mem_r8(obj + 0xC);
  switch (cls) {
  case 4:
    return enqueueVisibleClass4(obj); // 0x800770B8: queue B
  case 2:
  case 9:
    return enqueueQueueA(obj); // 0x80077084: queue A (v1==2 or v1==9)
  case 5:
    return enqueueQueueC(obj); // 0x800770F0: queue C
  default:
    return 0; // unknown class → jr ra at 0x80077068
  }
}

// Cull::enqueueQueueA — PC-native FUN_80077E7C body. Manual push of `obj` onto queue A (list ptr @
// CULL_QPTR[0] = 0x1F80013C, counter @ CULL_QCNT[0] = 0x1F800144, cap 24). Sibling of
// enqueueVisibleClass4 for queue B — same slti-24 gate + list-ptr decrement + write + counter bump.
// RE'd from disas 0x80077E7C..0x80077EB8. Six substrate callers: game/world/entity.cpp (4x),
// beh_variant_actor_sm, beh_jumptable_release_trigger.
uint32_t Cull::enqueueQueueA(uint32_t obj) {
  Core *c = core;
  submitLogRoll();
  int32_t cnt = c->mem_r16s(CULL_QCNT[0]);
  if (cnt >= CULL_QCAP[0]) {
    noteQueuePush(obj, 1, false);
    return 0;
  } // queue full — v0 = 0 (matches guest instruction path)
  noteQueuePush(obj, 1, true);
  uint32_t ptr = c->mem_r32(CULL_QPTR[0]);
  c->mem_w32(CULL_QPTR[0], ptr - 4);
  c->mem_w32(ptr - 4, obj);
  uint32_t newCnt = (uint32_t)cnt + 1u;
  c->mem_w16(CULL_QCNT[0], (uint16_t)newCnt);
  return newCnt; // v0 = old_counter + 1 (guest instruction path: addiu v0, a1, 1)
}

// Cull::enqueueQueueC — PC-native FUN_80077EFC body. Manual push onto queue C (list ptr @
// CULL_QPTR[2] = 0x1F800154, counter @ CULL_QCNT[2] = 0x1F80015C, cap 28). RE'd verbatim from disas
// 0x80077EFC..0x80077F38. Return convention matches enqueueQueueA (0 on cap-hit, new count on push).
uint32_t Cull::enqueueQueueC(uint32_t obj) {
  Core *c = core;
  submitLogRoll();
  int32_t cnt = c->mem_r16s(CULL_QCNT[2]);
  if (cnt >= CULL_QCAP[2]) {
    noteQueuePush(obj, 3, false);
    return 0;
  }
  noteQueuePush(obj, 3, true);
  uint32_t ptr = c->mem_r32(CULL_QPTR[2]);
  c->mem_w32(CULL_QPTR[2], ptr - 4);
  c->mem_w32(ptr - 4, obj);
  uint32_t newCnt = (uint32_t)cnt + 1u;
  c->mem_w16(CULL_QCNT[2], (uint16_t)newCnt);
  return newCnt;
}

// FUN_8007778C — camera-relative cull WRAPPER. Computes obj-cam delta (wrapping s16, sign-extended),
// zeros the cull scratchpad flags 0x1F800080/0x1F800084, then forwards to the per-object cull body
// FUN_8007712C via typed runtime address dispatch (so current-object tracking still fires).
// Camera pos @0x1F8000D0 (+2=X,+6=Z,+10=Y, u16). Was ov_cull_wrapper.
// Cull::wrapFrame — shared frame mirror for the whole cullWrapper* family (RE'd instruction-exact
// from authenticated executable/overlay evidence{0,1,2,4,5,7}.c: guest 0x8007778C/800777FC/80077ACC/800779D0/80077A4C/
// 800778E4). All six share the IDENTICAL prologue/epilogue shape:
//   addiu sp,sp,-24; sw ra,16(sp); <setup>; move ra,<per-site const>; jal FUN_8007712C;
//   lw ra,16(sp); addiu sp,sp,24; jr ra
// The `sw ra,16(sp)` spills the CALLER's LIVE incoming ra (whatever is currently in c->r[31])
// BEFORE the jal overwrites it with the per-site constant — mirroring that (instead of the old
// "leave unwired" workaround) makes the guest stack bytes byte-match the substrate with no SBS
// exclusion. `raConst` is the RE'd guest return address for this call site's jal to FUN_8007712C.
void Cull::wrapFrame(uint32_t raConst) {
  Core *c = core;
  uint32_t savedRa = c->r[31];
  c->r[29] -= 24;
  c->mem_w32(c->r[29] + 16, savedRa);
  c->r[31] = raConst;
  performBaseCullFramed(); // FUN_8007712C native (the jal target) — ITS OWN frame too
  c->r[31] = c->mem_r32(c->r[29] + 16);
  c->r[29] += 24;
}

// performBaseCullFramed — mirrors FUN_8007712C's OWN real 40-byte guest-stack frame (RE:
// authenticated executable/overlay evidence guest 0x8007712C: `addiu sp,-40; sw r19,28(sp) [BEFORE r19<-a0=obj];
// sw r16,16(sp) [BEFORE r16<-a1=dx]; sw r17,20(sp) [BEFORE r17<-a2=dy]; sw r18,24(sp)
// [BEFORE r18<-a3=dz]; sw ra,32(sp)`). Bug found + fixed 2026-07-08: wrapFrame() above only
// mirrored the OUTER wrapper's own frame (cullWrapper etc.'s `addiu sp,-24`); on the real
// substrate, that wrapper's jal to FUN_8007712C ALSO pushes FUN_8007712C's OWN nested -40 frame
// at that depth (visible in authenticated executable/overlay evidence) — a gap performBaseCull() (a pure-C++ leaf with
// no r29 use at all) never reproduced. The missing nested frame left the guest-stack bytes at
// that depth untouched on the native side, producing an SBS divergence at 0x801FE904..908
// wherever an UNRELATED later write (from other guest code reusing the same stack depth) differed
// from the substrate's own r16/r19 spill-then-restore. ONLY used from wrapFrame() (the guest-ABI
// path) — performBaseCull() itself stays unframed for its OTHER, native (non-guest-ABI) callers
// (Actor::boundsCull/boundsCullYOffset, cullWrapperFlag2()/cullWrap77acc()'s own unframed bodies),
// same reasoning as cullWrap77acc()/cullWrapperFlag2()'s framed/unframed split above.
void Cull::performBaseCullFramed() {
  Core *c = core;
  uint32_t save16 = c->r[16], save17 = c->r[17], save18 = c->r[18], save19 = c->r[19], saveRa = c->r[31];
  c->r[29] -= 40;
  c->mem_w32(c->r[29] + 28, save19); // sw r19,28(sp) — LIVE incoming r19 (before r19<-obj)
  c->mem_w32(c->r[29] + 16, save16); // sw r16,16(sp) — LIVE incoming r16 (before r16<-dx)
  c->mem_w32(c->r[29] + 20, save17); // sw r17,20(sp) — LIVE incoming r17 (before r17<-dy)
  c->mem_w32(c->r[29] + 24, save18); // sw r18,24(sp) — LIVE incoming r18 (before r18<-dz)
  c->mem_w32(c->r[29] + 32, saveRa); // sw ra,32(sp)

  performBaseCull();

  c->r[31] = c->mem_r32(c->r[29] + 32);
  c->r[18] = c->mem_r32(c->r[29] + 24);
  c->r[17] = c->mem_r32(c->r[29] + 20);
  c->r[16] = c->mem_r32(c->r[29] + 16);
  c->r[19] = c->mem_r32(c->r[29] + 28);
  c->r[29] += 40;
}

// FUN_8007778C — RA constant for the internal jal to FUN_8007712C (RE: authenticated executable/overlay evidence
// guest 0x8007778C, `c->r[31] = 0x800777ECu;`).
static constexpr uint32_t RA_8007778C = 0x800777ECu;
void Cull::cullWrapper() {
  Core *c = core;
  uint32_t obj = c->r[4];
  uint16_t camx = (uint16_t)c->mem_r16(0x1F8000D2u);
  uint16_t camz = (uint16_t)c->mem_r16(0x1F8000D6u);
  uint16_t camy = (uint16_t)c->mem_r16(0x1F8000DAu);
  c->mem_w32(0x1F800080u, 0);
  c->mem_w32(0x1F800084u, 0);
  c->r[5] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x2E) - camx);
  c->r[6] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x32) - camz);
  c->r[7] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x36) - camy);
  c->r[4] = obj;
  wrapFrame(RA_8007778C); // FUN_8007712C native — was typed runtime address dispatch
}

// FUN_80077870 — cull-wrapper variant: byte-identical to cullWrapper (obj in c->r[4], deltas
// computed from obj+0x2E/0x32/0x36 vs cam@0x1F8000D2/D6/DA), but writes 0x1F800084 = 1 (vs 0 for
// cullWrapper, 2 for cullWrapperFlag2, 4 for cullWrap77acc). Reached by a direct func_ call in the
// substrate + by-address from beh_typed_variant_router (via leafr1), never a plain native call.
//
// Its guest-visible behavior is the SAME shared shape as the whole cullWrapper* family (`addiu sp,-24;
// sw ra,16(sp); ...; move ra,0x800778D4; jal FUN_8007712C; lw ra,16(sp); addiu sp,24`). cullWrapper
// factors that into wrapFrame(); here it is written INLINE in the gen's store order (ra spill first,
// then the two flag writes) so the guest-frame descent/spill + the internal FUN_8007712C call are
// visible to the per-method port_check gate rather than hidden inside the wrapFrame() helper. The
// inner cull runs through performBaseCullFramed() — FUN_8007712C's OWN nested -40 frame — exactly as
// wrapFrame() does, so the guest stack is byte-identical to the substrate (and to cullWrapper).
// port_check verdict is UNPROVABLE, not FAIL: frame sizes (24/24), the store-width sequence
// ([32,32,32]) and the call count + ra-const (0x800778D4) all match the oracle; only the call TARGET
// is unresolvable, because the native reaches FUN_8007712C's body as the owned performBaseCullFramed
// method rather than a substrate guest 0x8007712C(c) — inherent to owning the cull body natively.
// ORACLE: guest 0x80077870
void Cull::cullWrapperFlag1() {
  Core *c = core;
  uint32_t obj = c->r[4];
  uint32_t savedRa = c->r[31];
  c->r[29] -= 24;                                    // addiu sp,-24
  c->mem_w32(c->r[29] + 16, savedRa);                // sw ra,16(sp) — LIVE incoming ra
  uint16_t camx = (uint16_t)c->mem_r16(0x1F8000D2u); // subtracted from obj+0x2E → r[5]
  uint16_t camz = (uint16_t)c->mem_r16(0x1F8000D6u); // subtracted from obj+0x32 → r[6]
  uint16_t camy = (uint16_t)c->mem_r16(0x1F8000DAu); // subtracted from obj+0x36 → r[7]
  c->mem_w32(0x1F800080u, 0);
  c->mem_w32(0x1F800084u, 1);
  c->r[5] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x2E) - camx);
  c->r[7] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x36) - camy);
  c->r[6] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x32) - camz);
  c->r[4] = obj;
  c->r[31] = 0x800778D4u;               // move ra,0x800778D4 — jal FUN_8007712C return
  performBaseCullFramed();              // FUN_8007712C native (its own nested -40 frame)
  c->r[31] = c->mem_r32(c->r[29] + 16); // lw ra,16(sp)
  c->r[29] += 24;                       // addiu sp,24
}

// FUN_800777FC — cull-wrapper variant: same taxi shape as cullWrapper (obj in c->r[4], deltas
// computed from obj+0x2E/0x32/0x36 vs cam@0x1F8000D2/D6/DA), but writes 0x1F800084 = 2 (vs 0 for
// cullWrapper). RE'd from disas 0x800777FC..0x8007786C. 3 callers in beh_id_compare_motion_dispatch.
// Deltas match cullWrapper: coord[0] = D2, coord[1] = D6, coord[2] = DA — the local names in
// cullWrapper (camz/camy for D6/DA) are misleading; the guest instruction path subtracts D6 from obj+0x32 (r[6])
// and DA from obj+0x36 (r[7]).
// FUN_800777FC — RA constant (RE: authenticated executable/overlay evidence guest 0x800777FC, `c->r[31] =
// 0x80077860u;`).
static constexpr uint32_t RA_800777FC = 0x80077860u;
// UNFRAMED — the public entry point EXISTING native beh_ callers (beh_id_compare_motion_dispatch.cpp,
// 3 call sites) already use as a plain C++ call. Bug found + fixed 2026-07-08: this method used to
// ALSO wrapFrame() unconditionally, which corrupted an arbitrary guest-stack region for these native
// callers (c->r[29] at their call sites is NOT a real guest sp belonging to this call — it's whatever
// the last unrelated guest call left it at). Framing now lives ONLY in cullWrapperFlag2Framed(),
// reached solely from the guest-ABI tomba::native::declareOverride trampoline.
void Cull::cullWrapperFlag2() {
  Core *c = core;
  uint32_t obj = c->r[4];
  uint16_t cam0 = (uint16_t)c->mem_r16(0x1F8000D2u); // subtracted from obj+0x2E → r[5]
  uint16_t cam1 = (uint16_t)c->mem_r16(0x1F8000D6u); // subtracted from obj+0x32 → r[6]
  uint16_t cam2 = (uint16_t)c->mem_r16(0x1F8000DAu); // subtracted from obj+0x36 → r[7]
  c->mem_w32(0x1F800080u, 0);
  c->mem_w32(0x1F800084u, 2);
  c->r[5] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x2E) - cam0);
  c->r[6] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x32) - cam1);
  c->r[7] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x36) - cam2);
  c->r[4] = obj;
  performBaseCull(); // FUN_8007712C native — no frame (see above)
}
void Cull::cullWrapperFlag2Framed() {
  Core *c = core;
  uint32_t saveRa = c->r[31];
  c->r[29] -= 24;
  c->mem_w32(c->r[29] + 16, saveRa);
  c->r[31] = RA_800777FC;
  cullWrapperFlag2();
  c->r[31] = c->mem_r32(c->r[29] + 16);
  c->r[29] += 24;
}

// FUN_80077ACC — cull-wrapper variant, caller-supplied position in a1/a2/a3 (not obj fields), flags
// 0x1F800080=1 / 0x1F800084=4 (vs the 0/0 form above). Makes the position camera-relative then calls
// the cull body 0x8007712C. Was ov_cull_wrap_77acc.
// FUN_80077ACC — RA constant (RE: authenticated executable/overlay evidence guest 0x80077ACC, `c->r[31] =
// 0x80077B28u;`).
static constexpr uint32_t RA_80077ACC = 0x80077B28u;
// UNFRAMED — the public entry point EXISTING native callers (beh_record_list_scanner.cpp,
// script_vm.cpp) already use as a plain C++ call. Same class of bug/fix as cullWrapperFlag2 above:
// framing lives ONLY in cullWrap77accFramed(), reached solely from the guest-ABI trampoline.
void Cull::cullWrap77acc() {
  Core *c = core;
  c->mem_w32(0x1F800080u, 1);
  c->mem_w32(0x1F800084u, 4);
  uint16_t cx = (uint16_t)c->mem_r16(0x1F8000D2u);
  uint16_t cz = (uint16_t)c->mem_r16(0x1F8000D6u);
  uint16_t cy = (uint16_t)c->mem_r16(0x1F8000DAu);
  c->r[5] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->r[5] - cx);
  c->r[6] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->r[6] - cz);
  c->r[7] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->r[7] - cy);
  performBaseCull(); // FUN_8007712C native — no frame (see above)
}
void Cull::cullWrap77accFramed() {
  Core *c = core;
  uint32_t saveRa = c->r[31];
  c->r[29] -= 24;
  c->mem_w32(c->r[29] + 16, saveRa);
  c->r[31] = RA_80077ACC;
  cullWrap77acc();
  c->r[31] = c->mem_r32(c->r[29] + 16);
  c->r[29] += 24;
}

// FUN_800779D0 — cull-wrapper variant: caller-supplied 3-component offset (a1/a2/a3, entering in
// r[5]/r[6]/r[7]) is ADDED to the object's own position (obj+0x2E/0x32/0x36) BEFORE the camera-
// relative subtraction. Flags 0/0 (same as cullWrapper). RE'd via Ghidra headless
// (scratch/decomp/cluster1.c: FUN_800779d0).
// FUN_800779D0 — RA constant (RE: authenticated executable/overlay evidence guest 0x800779D0, `c->r[31] =
// 0x80077A3Cu;`).
static constexpr uint32_t RA_800779D0 = 0x80077A3Cu;
void Cull::cullWrapperOffset() {
  Core *c = core;
  uint32_t obj = c->r[4];
  uint32_t offX = c->r[5], offZ = c->r[6], offY = c->r[7];
  uint16_t camx = (uint16_t)c->mem_r16(0x1F8000D2u);
  uint16_t camz = (uint16_t)c->mem_r16(0x1F8000D6u);
  uint16_t camy = (uint16_t)c->mem_r16(0x1F8000DAu);
  c->mem_w32(0x1F800080u, 0);
  c->mem_w32(0x1F800084u, 0);
  c->r[5] = (uint32_t)(int32_t)(int16_t)(uint16_t)(((uint16_t)c->mem_r16(obj + 0x2E) + offX) - camx);
  c->r[6] = (uint32_t)(int32_t)(int16_t)(uint16_t)(((uint16_t)c->mem_r16(obj + 0x32) + offZ) - camz);
  c->r[7] = (uint32_t)(int32_t)(int16_t)(uint16_t)(((uint16_t)c->mem_r16(obj + 0x36) + offY) - camy);
  c->r[4] = obj;
  wrapFrame(RA_800779D0);
}

// FUN_80077A4C — same offset-add shape as cullWrapperOffset, but writes 0x1F800080=1 / 0x1F800084=0
// (vs 0/0). RE'd via Ghidra headless (scratch/decomp/cluster1.c: FUN_80077a4c).
// FUN_80077A4C — RA constant (RE: authenticated executable/overlay evidence guest 0x80077A4C, `c->r[31] =
// 0x80077ABCu;`).
static constexpr uint32_t RA_80077A4C = 0x80077ABCu;
void Cull::cullWrapperOffsetFlag1() {
  Core *c = core;
  uint32_t obj = c->r[4];
  uint32_t offX = c->r[5], offZ = c->r[6], offY = c->r[7];
  uint16_t camx = (uint16_t)c->mem_r16(0x1F8000D2u);
  uint16_t camz = (uint16_t)c->mem_r16(0x1F8000D6u);
  uint16_t camy = (uint16_t)c->mem_r16(0x1F8000DAu);
  c->mem_w32(0x1F800080u, 1);
  c->mem_w32(0x1F800084u, 0);
  c->r[5] = (uint32_t)(int32_t)(int16_t)(uint16_t)(((uint16_t)c->mem_r16(obj + 0x2E) + offX) - camx);
  c->r[6] = (uint32_t)(int32_t)(int16_t)(uint16_t)(((uint16_t)c->mem_r16(obj + 0x32) + offZ) - camz);
  c->r[7] = (uint32_t)(int32_t)(int16_t)(uint16_t)(((uint16_t)c->mem_r16(obj + 0x36) + offY) - camy);
  c->r[4] = obj;
  wrapFrame(RA_80077A4C);
}

// FUN_800778E4 — cull-wrapper variant: a SINGLE caller-supplied offset (a1, entering in r[5]) is
// added ONLY to the object's Z-field (obj+0x32); X (obj+0x2E) and Y (obj+0x36) use the raw object
// position. Flags 0/0. RE'd via Ghidra headless (scratch/decomp/cluster1.c: FUN_800778e4).
// FUN_800778E4 — RA constant for the (reachable) live path (RE: authenticated executable/overlay evidence
// guest 0x800778E4, `c->r[31] = 0x80077948u;` — a second, unreachable dead block follows the
// first `return;` in the authenticated executable/overlay evidence; only the first block's ra is ever live).
static constexpr uint32_t RA_800778E4 = 0x80077948u;
void Cull::cullWrapperOffsetY() {
  Core *c = core;
  uint32_t obj = c->r[4];
  uint32_t offZ = c->r[5];
  uint16_t camx = (uint16_t)c->mem_r16(0x1F8000D2u);
  uint16_t camz = (uint16_t)c->mem_r16(0x1F8000D6u);
  uint16_t camy = (uint16_t)c->mem_r16(0x1F8000DAu);
  c->mem_w32(0x1F800080u, 0);
  c->mem_w32(0x1F800084u, 0);
  c->r[5] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x2E) - camx);
  c->r[6] = (uint32_t)(int32_t)(int16_t)(uint16_t)(((uint16_t)c->mem_r16(obj + 0x32) + offZ) - camz);
  c->r[7] = (uint32_t)(int32_t)(int16_t)(uint16_t)((uint16_t)c->mem_r16(obj + 0x36) - camy);
  c->r[4] = obj;
  wrapFrame(RA_800778E4);
}

// ---- Wiring (RESOLVED 2026-07-08): tomba::native::declareOverride for all 6 camera-relative wrappers -------
// The substrate reaches these via DIRECT `a direct guest-address call` call sites (jal, not jalr), so
// the override registry's typed runtime address dispatch interception is blind to them; tomba::native::declareOverride
// intercepts the recorded binary evidence's OWN image-qualified runtime dispatcher table, the same dual-registration
// pattern as game/math/gte_math.cpp and game/object/animation.cpp's applyFrame. Verification-gated: the test-only
// substrate reference) always runs the real original guest instructions body.

static void eov_cullWrapper(Core *c) {
  eng(c).cull.cullWrapper();
}
static void eov_cullWrapperFlag1(Core *c) {
  eng(c).cull.cullWrapperFlag1();
}
static void eov_cullWrapperFlag2(Core *c) {
  eng(c).cull.cullWrapperFlag2Framed();
}
static void eov_cullWrap77acc(Core *c) {
  eng(c).cull.cullWrap77accFramed();
}
static void eov_cullWrapperOffset(Core *c) {
  eng(c).cull.cullWrapperOffset();
}
static void eov_cullWrapperOffsetFlag1(Core *c) {
  eng(c).cull.cullWrapperOffsetFlag1();
}
static void eov_cullWrapperOffsetY(Core *c) {
  eng(c).cull.cullWrapperOffsetY();
}

void Cull::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(0x80077870u, "Cull::cullWrapperFlag1", eov_cullWrapperFlag1);
  natives.declare(0x8007778Cu, "Cull::cullWrapper", eov_cullWrapper);
  natives.declare(0x800777FCu, "Cull::cullWrapperFlag2", eov_cullWrapperFlag2);
  natives.declare(0x80077ACCu, "Cull::cullWrap77acc", eov_cullWrap77acc);
  natives.declare(0x800779D0u, "Cull::cullWrapperOffset", eov_cullWrapperOffset);
  natives.declare(0x80077A4Cu, "Cull::cullWrapperOffsetFlag1", eov_cullWrapperOffsetFlag1);
  natives.declare(0x800778E4u, "Cull::cullWrapperOffsetY", eov_cullWrapperOffsetY);
}

} // namespace tomba

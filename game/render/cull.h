// game/render/cull.h — PC-native visibility CULL / LOD subsystem.
//
// class Cull — instance subsystem owned by Engine. Holds the per-object cull body (FUN_8007712C), its
// camera-relative wrappers, and the standalone view-cone cull (FUN_8002B278). Visibility is the
// guest's own decision with its near/far limits and its cone widened with a wide canvas: obj+1 drives
// simulation as well as drawing, so margin objects simulate. The area's collision pass walks the same queues, so an
// object that simulates must be queued for it: one only the wider cone keeps, within retail's far limit, joins its
// queue before that pass (appendInReach), as retail would queue it on a wider screen. One only the draw distance
// keeps joins when the draw takes it (appendWidened): past retail's reach it would meet colliders retail never pairs
// with it (issue 0093). Such an object has no collision, so one that rests on another, or is a prop that would fall to
// one, is held past retail's reach: its handler hears it is culled, as in retail, and it is drawn in the pose its last
// simulated tick built (issue 0137).
#pragma once
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>
class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

class Cull {
public:
  Core *core = nullptr;

  // FUN_8007712C: taxi r[4]=obj, r[5]/[6]/[7]=camera-relative dx/dy/dz; sets obj[+1] and pushes the
  // per-class render queue, returns the flag in r[2]. Actor::boundsCull calls it directly.
  void performBaseCull();

  // cullWrapper (FUN_8007778C): camera-relative delta + flag reset → cull body. Taxi c->r[4] = object.
  // Was ov_cull_wrapper.
  void cullWrapper();

  // cullWrap77acc (FUN_80077ACC): cull-wrapper variant, caller-supplied position in r5/r6/r7 (flags
  // 1/4 rather than 0/0). Was ov_cull_wrap_77acc. UNFRAMED — this is the public entry point EXISTING
  // native beh_ callers (beh_record_list_scanner.cpp, script_vm.cpp) already use as a plain C++ call,
  // not through the guest ABI; at those call sites c->r[29] is NOT a real guest sp belonging to this
  // call; see cullWrap77accFramed()'s comment for why framing this method itself is a bug.
  void cullWrap77acc();

  // cullWrap77accFramed — GUEST-ABI ENTRY ONLY, used by the tomba::native::declareOverride trampoline
  // (gov_cullWrap77acc). Mirrors FUN_80077ACC's real `addiu sp,-24; sw ra,16(sp)` frame around
  // cullWrap77acc()'s body, for callers reached through the actual guest call graph (where
  // c->r[29] is a real guest sp). Do NOT call this from native C++ — see cullWrap77acc()'s comment
  // (bug found + fixed 2026-07-08: framing the shared public method broke its existing native
  // callers by pushing/popping a guest-stack frame against an unrelated, arbitrary sp).
  void cullWrap77accFramed();

  // coneCull2b278 (FUN_8002B278): standalone view-cone cull, sets node visible flag on keep. Taxi
  // c->r[4] = node. Was ov_cone_cull_2b278.
  void coneCull2b278();

  // cullWrapperFlag2 (FUN_800777FC): CULL WRAPPER variant of cullWrapper — same taxi shape (obj in
  // c->r[4], camera-relative delta computed from obj+0x2E/0x32/0x36), but writes MODE flag
  // *(u32)0x1F800084 = 2 (vs cullWrapper's 0 and cullWrap77acc's 4) before dispatching to the base
  // cull body. Body from disas 0x800777FC..0x8007786C. 3 callers in beh_id_compare_motion_dispatch.
  // UNFRAMED — see cullWrapperFlag2Framed()'s comment (same class of bug/fix as cullWrap77acc).
  void cullWrapperFlag2();

  // cullWrapperFlag2Framed — GUEST-ABI ENTRY ONLY, used by the tomba::native::declareOverride trampoline
  // (gov_cullWrapperFlag2). Mirrors FUN_800777FC's real `addiu sp,-24; sw ra,16(sp)` frame around
  // cullWrapperFlag2()'s body. Do NOT call from native C++ — see cullWrapperFlag2()'s comment.
  void cullWrapperFlag2Framed();

  // enqueueQueueC (FUN_80077EFC): MANUAL push of `obj` onto queue C (0x1F800154/0x1F80015C, cap 28) —
  // sibling of enqueueQueueA/enqueueVisibleClass4. Same slti-N gate + push + counter bump shape.
  // Returns 0 on cap-hit, new 1-based count on success (matches guest instruction path).
  uint32_t enqueueQueueC(uint32_t obj);

  // enqueueQueueA (FUN_80077E7C): MANUAL push of `obj` onto queue A (0x1F80013C/0x1F800144, cap 24) —
  // the render queue for object types 2/9 that cull_decide would auto-push. Six callers across
  // game/world/entity.cpp + game/ai/beh_* use this as an unconditional queue insert (early bail if
  // count >= 24; no visibility check). Body from disas 0x80077E7C.
  //
  // Returns v0 as the guest instruction path does — on cap-hit v0=0 (the slti's false result); on success v0 =
  // old_counter + 1 (i.e. the NEW 1-based count). beh_jumptable_release_trigger uses this return.
  uint32_t enqueueQueueA(uint32_t obj);

  // enqueueByClass (FUN_8007703C): CLASS-KEYED queue dispatcher. Sets obj[+1] = 1 (visible marker)
  // unconditionally, then dispatches to the appropriate queue based on obj[+0xC]:
  //   * class 4      → queue B (cap 40, sibling of enqueueVisibleClass4)
  //   * class 2 or 9 → queue A (cap 24, sibling of enqueueQueueA)
  //   * class 5      → queue C (cap 28, sibling of enqueueQueueC)
  //   * other        → no-op (returns 0)
  // Returns v0 = new 1-based count on push, 0 on cap-hit or unknown class (matches guest instruction path).
  uint32_t enqueueByClass(uint32_t obj);

  // Submission record: every queue push this frame, host memory only. `PSXPORT_DEBUG=cullpush` prints it.
  static constexpr int SUBMIT_CAP = 256; // beyond this we count, we do not store
  struct QueueSubmission {
    uint32_t node;
    uint8_t queue;
    uint8_t objClass;
    uint8_t type;
    bool accepted;
  };
  struct SubmitLog {
    int frame = -1;
    long culled = 0, kept = 0, routed = 0, capRejected = 0, overflow = 0;
    int n = 0;
    QueueSubmission entry[SUBMIT_CAP];
  };

  // enqueueVisibleClass4 (FUN_80077EBC): MANUAL push of `obj` onto render class 4's list — the same
  // list-add tail performBaseCull runs when the base cull KEEPS a class-4 object, but callable
  // directly by beh_ handlers whose scene-specific logic decides an object should render this frame
  // (bypassing the base cull test). Respects the cap-40 limit at *(0x1F800150). Callers set obj[+1]=1
  // themselves; this method only manipulates the queue. Was typed runtime address dispatch(0x80077EBCu) in 5+ handlers.
  uint32_t enqueueVisibleClass4(uint32_t obj); // returns v0 (new count on push, 0 on cap-hit)

  // Pushes this frame's objects only the wider cone keeps onto their queues; Engine::modePerFrameDispatch calls it
  // before the area's per-frame handler runs its collision pass.
  void appendInReach();
  // Pushes this frame's objects only the draw distance keeps (and the wider cone's, when no collision pass took
  // them) onto queue `queue` (0 A, 1 B, 2 C); a walker calls it as it takes the queue, a replayed draw included.
  void appendWidened(int queue);
  // What the last appendWidened of `queue` left out because the guest's queue (24, 40 and 28 slots) was full: a
  // walker draws them after the queue's own.
  [[nodiscard]] const std::vector<uint32_t> &pastQueue(int queue) const {
    return mPastQueue.at(queue);
  }
  // The objects this tick's culls left out for standing beside, behind or close to the camera, within their far limit:
  // they may still cast a shadow into the picture (ShadowCasters). A later cull of the tick may have kept one after
  // all.
  [[nodiscard]] const std::vector<uint32_t> &outsideView() const {
    return mOutsideView;
  }

  // cullWrapperFlag1 (FUN_80077870): CULL WRAPPER variant of cullWrapper — same taxi shape (obj in
  // c->r[4], camera-relative delta computed from obj+0x2E/0x32/0x36 vs cam@0x1F8000D2/D6/DA), but
  // writes MODE flag *(u32)0x1F800084 = 1 (vs cullWrapper's 0 and cullWrapperFlag2's 2) before
  // dispatching to the base cull body. FRAMED — shares the family's -24 frame, written INLINE (in the
  // gen store order) rather than via wrapFrame() so the frame+call are visible to port_check; the
  // inner cull still runs through performBaseCullFramed() (FUN_8007712C's nested -40 frame), so the
  // guest stack is byte-identical to cullWrapper. Reached only through the guest-ABI trampoline
  // (eov_cullWrapperFlag1) — the substrate reaches it by direct func_ call and beh_typed_variant_router
  // routes it by address, both through the override thunk, never as a plain native C++ call, so no
  // separate unframed public entry is needed.
  void cullWrapperFlag1();

  // cullWrapperOffset (FUN_800779D0): cull-wrapper variant — caller-supplied 3-component OFFSET
  // (a1/a2/a3) is ADDED to the object's own position (obj+0x2E/0x32/0x36) before the camera-
  // relative subtraction, flags 0/0 (same as cullWrapper). Taxi: c->r[4]=obj, r[5]/[6]/[7]=offset.
  void cullWrapperOffset();

  // cullWrapperOffsetFlag1 (FUN_80077A4C): same offset-add shape as cullWrapperOffset, but flags
  // 1/0 (matches cullWrap77acc's 0x1F800080=1, not its 0x1F800084=4). Taxi identical to
  // cullWrapperOffset.
  void cullWrapperOffsetFlag1();

  // cullWrapperOffsetY (FUN_800778E4): cull-wrapper variant — a SINGLE caller-supplied offset
  // (a1) is added ONLY to the object's Z-axis field (obj+0x32) before the camera-relative
  // subtraction; X (obj+0x2E) and Y (obx+0x36) use the raw object position. Flags 0/0. Taxi:
  // c->r[4]=obj, c->r[5]=offset.
  void cullWrapperOffsetY();

  // NOTE on wiring (RESOLVED 2026-07-08): this whole camera-relative-wrapper family (cullWrapper/
  // cullWrapperFlag2/cullWrap77acc/cullWrapperOffset/cullWrapperOffsetFlag1/cullWrapperOffsetY) is
  // now wired via tomba::native::declareOverride (see cull.cpp registerOverrides()). Each substrate body
  // (FUN_8007778C etc.) pushes a REAL guest-stack frame (`addiu sp,-24` + `sw ra,16(sp)`); the
  // 2026-07-08 wiring attempt diverged at 0x801FE906 because the native methods didn't replicate
  // that frame. Fixed by mirroring it: wrapFrame() descends the frame, spills the LIVE incoming
  // ra to the RE'd offset, sets ra to the per-site guest jal-return constant, runs the cull body,
  // then restores ra from the stack and ascends — byte-exact to the generated prologue/epilogue.
  void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  // wrapFrame — shared frame mirror for the whole cullWrapper* family: every one of the 6
  // variants has the IDENTICAL shape (`addiu sp,-24; sw ra,16(sp); ...; jal 0x8007712C; lw
  // ra,16(sp); addiu sp,24`), differing only in the guest ra constant used for the internal jal.
  // RE'd instruction-exact from authenticated executable/overlay evidence{0,1,2,4,5,7}.c (guest 0x8007778C/800777FC/
  // 80077ACC/800779D0/80077A4C/800778E4). Mirrors the descent + LIVE-ra spill + ascent around
  // performBaseCull() so the guest stack bytes byte-match the substrate (no SBS exclusion needed).
  void wrapFrame(uint32_t raConst);

  // performBaseCullFramed — mirrors FUN_8007712C's OWN real 40-byte guest-stack frame around
  // performBaseCull(). Used ONLY from wrapFrame() (the guest-ABI path); performBaseCull() itself
  // stays unframed for its other native callers. See cull.cpp for the full RE + bug history.
  void performBaseCullFramed();

  // Pure (read-only) cull decision — reproduces FUN_8007712c's control flow without committing
  // writes. queue: 0=none, 1=A, 2=B, 3=C.
  struct Decision {
    int kept;
    int wrote_state2;
    int queue;
    bool widened;   // kept only by the wider cone or the draw distance
    bool pastReach; // kept at or past retail's far limit
    bool outside;   // left out for the view, within the far limit
  };
  Decision decide();

  // The guest's cone threshold (cos x 1024) for a widened canvas: the cone's tangent grows with the frustum's
  // half-width. Unchanged at 4:3.
  int wideConeThreshold(int threshold) const;
  // The guest's far limit grown by the draw distance setting.
  static int farLimit(int retail);

  // coneCull2b278's body; commit!=0 also sets the node visible flag on keep.
  int coneCullBody(int commit);

  // Records one queue push (or one cap-rejected push) into mSubmit, rolling the log at the frame
  // boundary and emitting the `cullpush` census for the frame that just ended.
  void noteQueuePush(uint32_t obj, int queue, bool accepted);
  void submitLogRoll(); // frame boundary: flush the census, reset the log
  void submitLogFlush(const SubmitLog &log) const;
  SubmitLog mSubmit;
  bool push(uint32_t obj, int queue); // false when the queue is full
  void pushOrKeep(uint32_t obj, int queue);
  // The enhancement-only objects of the frame's culls, by queue: past retail's reach, and within it (the wider cone
  // only). Cleared by the first cull after a draw took them.
  std::array<std::vector<uint32_t>, 3> mWidened;
  std::array<std::vector<uint32_t>, 3> mInReach;
  std::array<std::vector<uint32_t>, 3> mRefused; // kept by the tick's culls for a full queue; cleared with them
  std::array<std::vector<uint32_t>, 3> mPastQueue;
  std::vector<uint32_t> mOutsideView; // cleared with them
  // The last pose an object's simulation built: whose it is, and where the object stood since it was first held.
  struct Posed {
    uint32_t handler;
    uint64_t place;
    bool held;
  };
  std::unordered_map<uint32_t, Posed> mPosed;
  // An object drawn past retail's reach without simulating, and the collision pass's last answer for it.
  struct Held {
    uint32_t obj;
    uint8_t contact;
  };
  std::array<std::vector<Held>, 3> mHeld; // cleared with the queues above
  // Whether `obj`, past retail's reach, stands in its last pose instead of simulating.
  bool holds(uint32_t obj);
  void simulated(uint32_t obj);
  bool mWidenedTaken = false;
  bool mInReachTaken = false;
};

} // namespace tomba
